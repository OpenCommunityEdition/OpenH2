/* ---------- headers */

#include "cseries/cseries.h"
#include "objects/object_types.h"

#include "cache/cache_files.h"
#include "cseries/profile.h"
#include "devices/device_controls.h"
#include "devices/device_definitions.h"
#include "devices/device_light_fixtures.h"
#include "devices/device_machines.h"
#include "devices/devices.h"
#include "items/equipment.h"
#include "items/garbage.h"
#include "items/item_definitions.h"
#include "items/items.h"
#include "items/projectiles.h"
#include "items/weapon_scenario_definitions.h"
#include "items/weapons.h"
#include "objects/objects.h"
#include "objects/scenery.h"
#include "objects/scenery_definitions.h"
#include "scenario/scenario.h"
#include "scenario/scenario_object_definitions.h"
#include "sound/sound_scenery.h"
#include "tag_files/tag_group_tags.h"
#include "units/bipeds.h"
#include "units/unit_dialogue.h"
#include "units/units.h"
#include "units/vehicles.h"

#include <stddef.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\objects\\object_types.cpp"

/* ---------- macros */

/* only the tools know the definitions of the tag blocks */
#ifdef TAG_BUILD
#define OBJECT_TYPE_TAG_BLOCK_DEFINITIONS(placement_tag_block_definition, palette_tag_block_definition) placement_tag_block_definition, palette_tag_block_definition,
#else
#define OBJECT_TYPE_TAG_BLOCK_DEFINITIONS(placement_tag_block_definition, palette_tag_block_definition)
#endif

#define assert_valid_object_type(line, object_type) \
	match_vassert(THIS_FILE, line, (object_type)>=0 && (object_type)<NUMBER_OF_OBJECT_TYPES, \
		csprintf(temporary, "#%d isn't a valid object type in [#0,#%d)", object_type, NUMBER_OF_OBJECT_TYPES))

/* ---------- globals */

object_type_definition object_data_definition =
{
	"object",													/* name */
	OBJECT_DEFINITION_TAG,										/* group_tag */
	sizeof(object_datum),										/* game_datum_size */
	NONE,														/* placement_tag_block_offset */
	NONE,														/* palette_tag_block_offset */
	NONE,														/* placement_tag_block_element_size */
	NULL,														/* initialize */
	NULL,														/* dispose */
	NULL,														/* initialize_for_new_map */
	NULL,														/* dispose_from_old_map */
	NULL,														/* datum_initialize_for_new_structure_bsp */
	NULL,														/* datum_dispose_from_old_structure_bsp */
	NULL,														/* datum_adjust_placement */
	NULL,														/* datum_new */
	NULL,														/* datum_place */
	NULL,														/* datum_delete */
	NULL,														/* datum_update */
	object_export_function_values,								/* datum_export_function_values */
	NULL,														/* handle_deleted_object */
	NULL,														/* handle_region_destroyed */
	NULL,														/* handle_parent_destroyed */
	NULL,														/* datum_preprocess_node_orientations */
	NULL,														/* datum_postprocess_node_matrices */
	NULL,														/* reset */
	NULL,														/* notify_impulse_sound */
	object_render_debug,										/* render_debug */
	OBJECT_TYPE_TAG_BLOCK_DEFINITIONS(NULL, NULL)
	{ &object_data_definition }	/* part_definitions */
};

object_type_definition unit_data_definition =
{
	"unit",														/* name */
	UNIT_DEFINITION_TAG,										/* group_tag */
	sizeof(unit_datum),											/* game_datum_size */
	NONE,														/* placement_tag_block_offset */
	NONE,														/* palette_tag_block_offset */
	NONE,														/* placement_tag_block_element_size */
	units_initialize,											/* initialize */
	units_dispose,												/* dispose */
	units_initialize_for_new_map,								/* initialize_for_new_map */
	units_dispose_from_old_map,									/* dispose_from_old_map */
	NULL,														/* datum_initialize_for_new_structure_bsp */
	NULL,														/* datum_dispose_from_old_structure_bsp */
	NULL,														/* datum_adjust_placement */
	unit_new,													/* datum_new */
	NULL,														/* datum_place */
	unit_delete,												/* datum_delete */
	unit_update,												/* datum_update */
	unit_export_function_values,								/* datum_export_function_values */
	unit_handle_deleted_object,									/* handle_deleted_object */
	unit_handle_region_destroyed,								/* handle_region_destroyed */
	NULL,														/* handle_parent_destroyed */
	unit_preprocess_node_orientations,							/* datum_preprocess_node_orientations */
	unit_postprocess_node_matrices,								/* datum_postprocess_node_matrices */
	NULL,														/* reset */
	unit_notify_impulse_sound,									/* notify_impulse_sound */
	unit_render_debug,											/* render_debug */
	OBJECT_TYPE_TAG_BLOCK_DEFINITIONS(NULL, NULL)
	{ &object_data_definition, &unit_data_definition }	/* part_definitions */
};

object_type_definition biped_data_definition =
{
	"biped",													/* name */
	BIPED_DEFINITION_TAG,										/* group_tag */
	sizeof(biped_datum),										/* game_datum_size */
	offsetof(scenario, bipeds),									/* placement_tag_block_offset */
	offsetof(scenario, biped_palette),							/* palette_tag_block_offset */
	sizeof(s_scenario_biped),									/* placement_tag_block_element_size */
	bipeds_initialize,											/* initialize */
	bipeds_dispose,												/* dispose */
	bipeds_initialize_for_new_map,								/* initialize_for_new_map */
	bipeds_dispose_from_old_map,								/* dispose_from_old_map */
	biped_initialize_for_new_structure_bsp,						/* datum_initialize_for_new_structure_bsp */
	biped_dispose_from_old_structure_bsp,						/* datum_dispose_from_old_structure_bsp */
	biped_adjust_placement,										/* datum_adjust_placement */
	biped_new,													/* datum_new */
	(object_type_place_function)biped_place,					/* datum_place */
	biped_delete,												/* datum_delete */
	biped_update,												/* datum_update */
	biped_export_function_values,								/* datum_export_function_values */
	NULL,														/* handle_deleted_object */
	NULL,														/* handle_region_destroyed */
	NULL,														/* handle_parent_destroyed */
	biped_preprocess_node_orientations,							/* datum_preprocess_node_orientations */
	biped_postprocess_node_orientations,						/* datum_postprocess_node_matrices */
	biped_reset,												/* reset */
	NULL,														/* notify_impulse_sound */
	biped_render_debug,											/* render_debug */
	OBJECT_TYPE_TAG_BLOCK_DEFINITIONS(&scenario_biped_block, &scenario_biped_palette_block)
	{ &object_data_definition, &unit_data_definition, &biped_data_definition }	/* part_definitions */
};

object_type_definition vehicle_data_definition =
{
	"vehicle",													/* name */
	VEHICLE_DEFINITION_TAG,										/* group_tag */
	sizeof(vehicle_datum),										/* game_datum_size */
	offsetof(scenario, vehicles),								/* placement_tag_block_offset */
	offsetof(scenario, vehicle_palette),						/* palette_tag_block_offset */
	sizeof(s_scenario_vehicle),									/* placement_tag_block_element_size */
	vehicles_initialize,										/* initialize */
	vehicles_dispose,											/* dispose */
	vehicles_initialize_for_new_map,							/* initialize_for_new_map */
	vehicles_dispose_from_old_map,								/* dispose_from_old_map */
	NULL,														/* datum_initialize_for_new_structure_bsp */
	NULL,														/* datum_dispose_from_old_structure_bsp */
	NULL,														/* datum_adjust_placement */
	vehicle_new,												/* datum_new */
	(object_type_place_function)vehicle_place,					/* datum_place */
	vehicle_delete,												/* datum_delete */
	vehicle_update,												/* datum_update */
	vehicle_export_function_values,								/* datum_export_function_values */
	NULL,														/* handle_deleted_object */
	NULL,														/* handle_region_destroyed */
	NULL,														/* handle_parent_destroyed */
	vehicle_preprocess_node_orientations,						/* datum_preprocess_node_orientations */
	NULL,														/* datum_postprocess_node_matrices */
	vehicle_reset,												/* reset */
	NULL,														/* notify_impulse_sound */
	vehicle_render_debug,										/* render_debug */
	OBJECT_TYPE_TAG_BLOCK_DEFINITIONS(&scenario_vehicle_block, &scenario_vehicle_palette_block)
	{ &object_data_definition, &unit_data_definition, &vehicle_data_definition }	/* part_definitions */
};

object_type_definition item_data_definition =
{
	"item",														/* name */
	ITEM_DEFINITION_TAG,										/* group_tag */
	sizeof(item_datum),											/* game_datum_size */
	NONE,														/* placement_tag_block_offset */
	NONE,														/* palette_tag_block_offset */
	NONE,														/* placement_tag_block_element_size */
	items_initialize,											/* initialize */
	items_dispose,												/* dispose */
	items_initialize_for_new_map,								/* initialize_for_new_map */
	items_dispose_from_old_map,									/* dispose_from_old_map */
	NULL,														/* datum_initialize_for_new_structure_bsp */
	NULL,														/* datum_dispose_from_old_structure_bsp */
	NULL,														/* datum_adjust_placement */
	item_new,													/* datum_new */
	NULL,														/* datum_place */
	item_delete,												/* datum_delete */
	item_update,												/* datum_update */
	NULL,														/* datum_export_function_values */
	NULL,														/* handle_deleted_object */
	NULL,														/* handle_region_destroyed */
	NULL,														/* handle_parent_destroyed */
	NULL,														/* datum_preprocess_node_orientations */
	NULL,														/* datum_postprocess_node_matrices */
	NULL,														/* reset */
	NULL,														/* notify_impulse_sound */
	NULL,														/* render_debug */
	OBJECT_TYPE_TAG_BLOCK_DEFINITIONS(NULL, NULL)
	{ &object_data_definition, &item_data_definition }	/* part_definitions */
};

object_type_definition weapon_data_definition =
{
	"weapon",													/* name */
	WEAPON_DEFINITION_TAG,										/* group_tag */
	sizeof(weapon_datum),										/* game_datum_size */
	offsetof(scenario, weapons),								/* placement_tag_block_offset */
	offsetof(scenario, weapon_palette),							/* palette_tag_block_offset */
	sizeof(s_scenario_weapon),									/* placement_tag_block_element_size */
	weapons_initialize,											/* initialize */
	weapons_dispose,											/* dispose */
	weapons_initialize_for_new_map,								/* initialize_for_new_map */
	weapons_dispose_from_old_map,								/* dispose_from_old_map */
	NULL,														/* datum_initialize_for_new_structure_bsp */
	NULL,														/* datum_dispose_from_old_structure_bsp */
	NULL,														/* datum_adjust_placement */
	weapon_new,													/* datum_new */
	(object_type_place_function)weapon_place,					/* datum_place */
	weapon_delete,												/* datum_delete */
	weapon_update,												/* datum_update */
	weapon_export_function_values,								/* datum_export_function_values */
	NULL,														/* handle_deleted_object */
	NULL,														/* handle_region_destroyed */
	NULL,														/* handle_parent_destroyed */
	weapon_preprocess_node_orientations,						/* datum_preprocess_node_orientations */
	NULL,														/* datum_postprocess_node_matrices */
	NULL,														/* reset */
	NULL,														/* notify_impulse_sound */
	NULL,														/* render_debug */
	OBJECT_TYPE_TAG_BLOCK_DEFINITIONS(&scenario_weapon_block, &scenario_weapon_palette_block)
	{ &object_data_definition, &item_data_definition, &weapon_data_definition }	/* part_definitions */
};

object_type_definition equipment_data_definition =
{
	"equipment",												/* name */
	EQUIPMENT_DEFINITION_TAG,									/* group_tag */
	sizeof(equipment_datum),									/* game_datum_size */
	offsetof(scenario, equipment),								/* placement_tag_block_offset */
	offsetof(scenario, equipment_palette),						/* palette_tag_block_offset */
	sizeof(s_scenario_equipment),								/* placement_tag_block_element_size */
	NULL,														/* initialize */
	NULL,														/* dispose */
	NULL,														/* initialize_for_new_map */
	NULL,														/* dispose_from_old_map */
	NULL,														/* datum_initialize_for_new_structure_bsp */
	NULL,														/* datum_dispose_from_old_structure_bsp */
	NULL,														/* datum_adjust_placement */
	NULL,														/* datum_new */
	(object_type_place_function)equipment_place,				/* datum_place */
	NULL,														/* datum_delete */
	NULL,														/* datum_update */
	NULL,														/* datum_export_function_values */
	NULL,														/* handle_deleted_object */
	NULL,														/* handle_region_destroyed */
	NULL,														/* handle_parent_destroyed */
	NULL,														/* datum_preprocess_node_orientations */
	NULL,														/* datum_postprocess_node_matrices */
	NULL,														/* reset */
	NULL,														/* notify_impulse_sound */
	NULL,														/* render_debug */
	OBJECT_TYPE_TAG_BLOCK_DEFINITIONS(&scenario_equipment_block, &scenario_equipment_palette_block)
	{ &object_data_definition, &item_data_definition, &equipment_data_definition }	/* part_definitions */
};

object_type_definition garbage_data_definition =
{
	"garbage",													/* name */
	GARBAGE_DEFINITION_TAG,										/* group_tag */
	sizeof(garbage_datum),										/* game_datum_size */
	NONE,														/* placement_tag_block_offset */
	NONE,														/* palette_tag_block_offset */
	NONE,														/* placement_tag_block_element_size */
	NULL,														/* initialize */
	NULL,														/* dispose */
	NULL,														/* initialize_for_new_map */
	NULL,														/* dispose_from_old_map */
	NULL,														/* datum_initialize_for_new_structure_bsp */
	NULL,														/* datum_dispose_from_old_structure_bsp */
	NULL,														/* datum_adjust_placement */
	garbage_new,												/* datum_new */
	NULL,														/* datum_place */
	NULL,														/* datum_delete */
	garbage_update,												/* datum_update */
	NULL,														/* datum_export_function_values */
	NULL,														/* handle_deleted_object */
	NULL,														/* handle_region_destroyed */
	NULL,														/* handle_parent_destroyed */
	NULL,														/* datum_preprocess_node_orientations */
	NULL,														/* datum_postprocess_node_matrices */
	NULL,														/* reset */
	NULL,														/* notify_impulse_sound */
	NULL,														/* render_debug */
	OBJECT_TYPE_TAG_BLOCK_DEFINITIONS(NULL, NULL)
	{ &object_data_definition, &item_data_definition, &garbage_data_definition }	/* part_definitions */
};

object_type_definition projectile_data_definition =
{
	"projectile",												/* name */
	PROJECTILE_DEFINITION_TAG,									/* group_tag */
	sizeof(projectile_datum),									/* game_datum_size */
	NONE,														/* placement_tag_block_offset */
	NONE,														/* palette_tag_block_offset */
	NONE,														/* placement_tag_block_element_size */
	projectiles_initialize,										/* initialize */
	projectiles_dispose,										/* dispose */
	projectiles_initialize_for_new_map,							/* initialize_for_new_map */
	projectiles_dispose_from_old_map,							/* dispose_from_old_map */
	NULL,														/* datum_initialize_for_new_structure_bsp */
	NULL,														/* datum_dispose_from_old_structure_bsp */
	NULL,														/* datum_adjust_placement */
	projectile_new,												/* datum_new */
	NULL,														/* datum_place */
	projectile_delete,											/* datum_delete */
	projectile_update,											/* datum_update */
	projectile_export_function_values,							/* datum_export_function_values */
	projectile_handle_deleted_object,							/* handle_deleted_object */
	NULL,														/* handle_region_destroyed */
	projectile_handle_parent_destroyed,							/* handle_parent_destroyed */
	NULL,														/* datum_preprocess_node_orientations */
	NULL,														/* datum_postprocess_node_matrices */
	NULL,														/* reset */
	NULL,														/* notify_impulse_sound */
	NULL,														/* render_debug */
	OBJECT_TYPE_TAG_BLOCK_DEFINITIONS(NULL, NULL)
	{ &object_data_definition, &projectile_data_definition }	/* part_definitions */
};

object_type_definition scenery_data_definition =
{
	"scenery",													/* name */
	SCENERY_DEFINITION_TAG,										/* group_tag */
	sizeof(scenery_datum),										/* game_datum_size */
	offsetof(scenario, scenery),								/* placement_tag_block_offset */
	offsetof(scenario, scenery_palette),						/* palette_tag_block_offset */
	sizeof(s_scenario_scenery),									/* placement_tag_block_element_size */
	scenery_initialize,											/* initialize */
	scenery_dispose,											/* dispose */
	scenery_initialize_for_new_map,								/* initialize_for_new_map */
	scenery_dispose_from_old_map,								/* dispose_from_old_map */
	NULL,														/* datum_initialize_for_new_structure_bsp */
	NULL,														/* datum_dispose_from_old_structure_bsp */
	NULL,														/* datum_adjust_placement */
	scenery_new,												/* datum_new */
	(object_type_place_function)scenery_place,					/* datum_place */
	scenery_delete,												/* datum_delete */
	scenery_update,												/* datum_update */
	NULL,														/* datum_export_function_values */
	NULL,														/* handle_deleted_object */
	NULL,														/* handle_region_destroyed */
	NULL,														/* handle_parent_destroyed */
	NULL,														/* datum_preprocess_node_orientations */
	NULL,														/* datum_postprocess_node_matrices */
	NULL,														/* reset */
	NULL,														/* notify_impulse_sound */
	NULL,														/* render_debug */
	OBJECT_TYPE_TAG_BLOCK_DEFINITIONS(&scenario_scenery_block, &scenario_scenery_palette_block)
	{ &object_data_definition, &scenery_data_definition }	/* part_definitions */
};

object_type_definition sound_scenery_data_definition =
{
	"sound_scenery",											/* name */
	SOUND_SCENERY_DEFINITION_TAG,								/* group_tag */
	sizeof(sound_scenery_datum),								/* game_datum_size */
	offsetof(scenario, sound_scenery),							/* placement_tag_block_offset */
	offsetof(scenario, sound_scenery_palette),					/* palette_tag_block_offset */
	sizeof(s_scenario_sound_scenery),							/* placement_tag_block_element_size */
	NULL,														/* initialize */
	NULL,														/* dispose */
	NULL,														/* initialize_for_new_map */
	NULL,														/* dispose_from_old_map */
	NULL,														/* datum_initialize_for_new_structure_bsp */
	NULL,														/* datum_dispose_from_old_structure_bsp */
	NULL,														/* datum_adjust_placement */
	sound_scenery_new,											/* datum_new */
	NULL,														/* datum_place */
	sound_scenery_delete,										/* datum_delete */
	NULL,														/* datum_update */
	NULL,														/* datum_export_function_values */
	NULL,														/* handle_deleted_object */
	NULL,														/* handle_region_destroyed */
	NULL,														/* handle_parent_destroyed */
	NULL,														/* datum_preprocess_node_orientations */
	NULL,														/* datum_postprocess_node_matrices */
	NULL,														/* reset */
	NULL,														/* notify_impulse_sound */
	NULL,														/* render_debug */
	OBJECT_TYPE_TAG_BLOCK_DEFINITIONS(&scenario_sound_scenery_block, &scenario_sound_scenery_palette_block)
	{ &object_data_definition, &sound_scenery_data_definition }	/* part_definitions */
};

object_type_definition device_data_definition =
{
	"device",													/* name */
	DEVICE_DEFINITION_TAG,										/* group_tag */
	sizeof(device_datum),										/* game_datum_size */
	NONE,														/* placement_tag_block_offset */
	NONE,														/* palette_tag_block_offset */
	NONE,														/* placement_tag_block_element_size */
	devices_initialize,											/* initialize */
	devices_dispose,											/* dispose */
	devices_initialize_for_new_map,								/* initialize_for_new_map */
	devices_dispose_from_old_map,								/* dispose_from_old_map */
	NULL,														/* datum_initialize_for_new_structure_bsp */
	NULL,														/* datum_dispose_from_old_structure_bsp */
	NULL,														/* datum_adjust_placement */
	device_new,													/* datum_new */
	NULL,														/* datum_place */
	device_delete,												/* datum_delete */
	device_update,												/* datum_update */
	device_export_function_values,								/* datum_export_function_values */
	NULL,														/* handle_deleted_object */
	NULL,														/* handle_region_destroyed */
	NULL,														/* handle_parent_destroyed */
	device_preprocess_node_orientations,						/* datum_preprocess_node_orientations */
	NULL,														/* datum_postprocess_node_matrices */
	NULL,														/* reset */
	NULL,														/* notify_impulse_sound */
	device_render_debug,										/* render_debug */
	OBJECT_TYPE_TAG_BLOCK_DEFINITIONS(NULL, NULL)
	{ &object_data_definition, &device_data_definition }	/* part_definitions */
};

object_type_definition machine_data_definition =
{
	"machine",													/* name */
	MACHINE_DEFINITION_TAG,										/* group_tag */
	sizeof(machine_datum),										/* game_datum_size */
	offsetof(scenario, machines),								/* placement_tag_block_offset */
	offsetof(scenario, machine_palette),						/* palette_tag_block_offset */
	sizeof(s_scenario_machine),									/* placement_tag_block_element_size */
	machines_initialize,										/* initialize */
	machines_dispose,											/* dispose */
	machines_initialize_for_new_map,							/* initialize_for_new_map */
	machines_dispose_from_old_map,								/* dispose_from_old_map */
	NULL,														/* datum_initialize_for_new_structure_bsp */
	NULL,														/* datum_dispose_from_old_structure_bsp */
	NULL,														/* datum_adjust_placement */
	machine_new,												/* datum_new */
	(object_type_place_function)machine_place,					/* datum_place */
	machine_delete,												/* datum_delete */
	machine_update,												/* datum_update */
	NULL,														/* datum_export_function_values */
	NULL,														/* handle_deleted_object */
	NULL,														/* handle_region_destroyed */
	NULL,														/* handle_parent_destroyed */
	NULL,														/* datum_preprocess_node_orientations */
	NULL,														/* datum_postprocess_node_matrices */
	NULL,														/* reset */
	NULL,														/* notify_impulse_sound */
	NULL,														/* render_debug */
	OBJECT_TYPE_TAG_BLOCK_DEFINITIONS(&scenario_machine_block, &scenario_machine_palette_block)
	{ &object_data_definition, &device_data_definition, &machine_data_definition }	/* part_definitions */
};

object_type_definition control_data_definition =
{
	"control",													/* name */
	CONTROL_DEFINITION_TAG,										/* group_tag */
	sizeof(control_datum),										/* game_datum_size */
	offsetof(scenario, controls),								/* placement_tag_block_offset */
	offsetof(scenario, control_palette),						/* palette_tag_block_offset */
	sizeof(s_scenario_control),									/* placement_tag_block_element_size */
	controls_initialize,										/* initialize */
	controls_dispose,											/* dispose */
	controls_initialize_for_new_map,							/* initialize_for_new_map */
	controls_dispose_from_old_map,								/* dispose_from_old_map */
	NULL,														/* datum_initialize_for_new_structure_bsp */
	NULL,														/* datum_dispose_from_old_structure_bsp */
	NULL,														/* datum_adjust_placement */
	control_new,												/* datum_new */
	(object_type_place_function)control_place,					/* datum_place */
	control_delete,												/* datum_delete */
	control_update,												/* datum_update */
	NULL,														/* datum_export_function_values */
	NULL,														/* handle_deleted_object */
	NULL,														/* handle_region_destroyed */
	NULL,														/* handle_parent_destroyed */
	NULL,														/* datum_preprocess_node_orientations */
	NULL,														/* datum_postprocess_node_matrices */
	NULL,														/* reset */
	NULL,														/* notify_impulse_sound */
	NULL,														/* render_debug */
	OBJECT_TYPE_TAG_BLOCK_DEFINITIONS(&scenario_control_block, &scenario_control_palette_block)
	{ &object_data_definition, &device_data_definition, &control_data_definition }	/* part_definitions */
};

object_type_definition light_fixture_data_definition =
{
	"light_fixture",											/* name */
	LIGHT_FIXTURE_DEFINITION_TAG,								/* group_tag */
	sizeof(light_fixture_datum),								/* game_datum_size */
	offsetof(scenario, light_fixtures),							/* placement_tag_block_offset */
	offsetof(scenario, light_fixture_palette),					/* palette_tag_block_offset */
	sizeof(s_scenario_light_fixture),							/* placement_tag_block_element_size */
	light_fixtures_initialize,									/* initialize */
	light_fixtures_dispose,										/* dispose */
	light_fixtures_initialize_for_new_map,						/* initialize_for_new_map */
	light_fixtures_dispose_from_old_map,						/* dispose_from_old_map */
	NULL,														/* datum_initialize_for_new_structure_bsp */
	NULL,														/* datum_dispose_from_old_structure_bsp */
	NULL,														/* datum_adjust_placement */
	light_fixture_new,											/* datum_new */
	(object_type_place_function)light_fixture_place,			/* datum_place */
	light_fixture_delete,										/* datum_delete */
	light_fixture_update,										/* datum_update */
	NULL,														/* datum_export_function_values */
	NULL,														/* handle_deleted_object */
	NULL,														/* handle_region_destroyed */
	NULL,														/* handle_parent_destroyed */
	NULL,														/* datum_preprocess_node_orientations */
	NULL,														/* datum_postprocess_node_matrices */
	NULL,														/* reset */
	NULL,														/* notify_impulse_sound */
	NULL,														/* render_debug */
	OBJECT_TYPE_TAG_BLOCK_DEFINITIONS(&scenario_light_fixture_block, &scenario_light_fixture_palette_block)
	{ &object_data_definition, &device_data_definition, &light_fixture_data_definition }	/* part_definitions */
};

object_type_definition *object_type_definitions[NUMBER_OF_OBJECT_TYPES] =
{
	&biped_data_definition,
	&vehicle_data_definition,
	&weapon_data_definition,
	&equipment_data_definition,
	&garbage_data_definition,
	&projectile_data_definition,
	&scenery_data_definition,
	&machine_data_definition,
	&control_data_definition,
	&light_fixture_data_definition,
	&sound_scenery_data_definition
};

object_type_definition *first_object_type_definition;

/* ---------- code */

object_type_definition *object_type_definition_get(short object_type)
{
	assert_valid_object_type(692, object_type);
	match_assert(THIS_FILE, 693, object_type_definitions[object_type]);
	match_assert(THIS_FILE, 694, object_type_definitions[object_type]->group_tag);

	return object_type_definitions[object_type];
}

short object_type_get_datum_size(short object_type)
{
	assert_valid_object_type(703, object_type);
	match_assert(THIS_FILE, 704, object_type_definitions[object_type]);

	return object_type_definitions[object_type]->game_datum_size;
}

char const *object_type_get_name(short object_type)
{
	assert_valid_object_type(713, object_type);
	match_assert(THIS_FILE, 714, object_type_definitions[object_type]);

	return object_type_definitions[object_type]->name;
}

void object_type_get_placement_tag_block(short object_type, long *tag_block_offset, long *tag_block_element_size)
{
	assert_valid_object_type(725, object_type);
	match_assert(THIS_FILE, 726, object_type_definitions[object_type]);
	match_assert(THIS_FILE, 728, tag_block_offset);
	match_assert(THIS_FILE, 729, tag_block_element_size);

	*tag_block_offset = object_type_definitions[object_type]->placement_tag_block_offset;
	*tag_block_element_size = object_type_definitions[object_type]->placement_tag_block_element_size;
}

long object_type_get_palette_tag_block_offset(short object_type)
{
	assert_valid_object_type(740, object_type);
	match_assert(THIS_FILE, 741, object_type_definitions[object_type]);

	return object_type_definitions[object_type]->palette_tag_block_offset;
}

short object_type_from_group_tag(unsigned long group_tag)
{
	short result_object_type = NONE;

	for (short object_type = 0; object_type < NUMBER_OF_OBJECT_TYPES; object_type++)
	{
		object_type_definition const *definition = object_type_definition_get(object_type);

		if (definition->group_tag == group_tag)
		{
			result_object_type = object_type;
			break;
		}
	}

	return result_object_type;
}

short object_type_from_definition_index(long definition_index)
{
	unsigned long definition_group_tag = tag_get_group_tag(definition_index);

	return object_type_from_group_tag(definition_group_tag);
}

void object_types_initialize(void)
{
	object_type_definition **reference = &first_object_type_definition;

	for (short object_type = 0; object_type < NUMBER_OF_OBJECT_TYPES; object_type++)
	{
		object_type_definition *definition = object_type_definition_get(object_type);

		match_assert(THIS_FILE, 786, !definition->next);

		*reference = definition;
		reference = &definition->next;

		for (short child_index = 0; child_index < MAXIMUM_OBJECT_TYPE_PART_DEFINITIONS; child_index++)
		{
			object_type_definition *child_definition = definition->part_definitions[child_index];

			if (child_definition == NULL)
			{
				break;
			}

			if (child_definition->next == NULL)
			{
				*reference = child_definition;
				reference = &child_definition->next;
			}
		}
	}

	*reference = NULL;

	for (object_type_definition *definition = first_object_type_definition; definition != NULL; definition = definition->next)
	{
		if (definition->initialize != NULL)
		{
			definition->initialize();
		}
	}
}

void object_types_dispose(void)
{
	for (object_type_definition *definition = first_object_type_definition; definition != NULL; definition = definition->next)
	{
		if (definition->dispose != NULL)
		{
			definition->dispose();
		}
	}
}

void object_types_initialize_for_new_map(void)
{
	for (object_type_definition *definition = first_object_type_definition; definition != NULL; definition = definition->next)
	{
		if (definition->initialize_for_new_map != NULL)
		{
			definition->initialize_for_new_map();
		}
	}
}

void object_types_dispose_from_old_map(void)
{
	for (object_type_definition *definition = first_object_type_definition; definition != NULL; definition = definition->next)
	{
		if (definition->dispose_from_old_map != NULL)
		{
			definition->dispose_from_old_map();
		}
	}
}

void object_type_initialize_for_new_structure_bsp(long object_index)
{
	object_datum const *object = object_get(object_index);
	object_type_definition const *definition = object_type_definition_get(object->object.type);
	short part_index;

	for (part_index = 0; definition->part_definitions[part_index] != NULL; part_index++)
	{
		object_type_definition const *part_definition = definition->part_definitions[part_index];

		if (part_definition->datum_initialize_for_new_structure_bsp != NULL)
		{
			part_definition->datum_initialize_for_new_structure_bsp(object_index);
		}
	}
}

void object_type_dispose_from_old_structure_bsp(long object_index)
{
	object_datum const *object = object_get(object_index);
	object_type_definition const *definition = object_type_definition_get(object->object.type);
	short part_index;

	for (part_index = 0; definition->part_definitions[part_index] != NULL; part_index++)
	{
		object_type_definition const *part_definition = definition->part_definitions[part_index];

		if (part_definition->datum_dispose_from_old_structure_bsp != NULL)
		{
			part_definition->datum_dispose_from_old_structure_bsp(object_index);
		}
	}
}

void object_type_adjust_placement(long object_index, object_placement_data *data)
{
	object_datum const *object = object_get(object_index);
	object_type_definition const *definition = object_type_definition_get(object->object.type);
	short part_index;

	for (part_index = 0; definition->part_definitions[part_index] != NULL; part_index++)
	{
		object_type_definition const *part_definition = definition->part_definitions[part_index];

		if (part_definition->datum_adjust_placement != NULL)
		{
			part_definition->datum_adjust_placement(object_index, data);
		}
	}
}

bool object_type_new(long object_index)
{
	object_datum const *object = object_get(object_index);
	object_type_definition const *definition = object_type_definition_get(object->object.type);
	short part_index;
	bool success = true;

	for (part_index = 0; definition->part_definitions[part_index] != NULL; part_index++)
	{
		object_type_definition const *part_definition = definition->part_definitions[part_index];

		if (part_definition->datum_new != NULL)
		{
			success = success && part_definition->datum_new(object_index);
		}
	}

	return success;
}

void object_type_place(long object_index, s_scenario_object *scenario_object)
{
	object_datum const *object = object_get(object_index);
	object_type_definition const *definition = object_type_definition_get(object->object.type);
	short part_index;

	for (part_index = 0; definition->part_definitions[part_index] != NULL; part_index++)
	{
		object_type_definition const *part_definition = definition->part_definitions[part_index];

		if (part_definition->datum_place != NULL)
		{
			part_definition->datum_place(object_index, scenario_object);
		}
	}
}

void object_type_delete(long object_index)
{
	object_datum const *object = object_get(object_index);
	object_type_definition const *definition = object_type_definition_get(object->object.type);
	short part_index;

	for (part_index = 0; definition->part_definitions[part_index] != NULL; part_index++)
	{
		object_type_definition const *part_definition = definition->part_definitions[part_index];

		if (part_definition->datum_delete != NULL)
		{
			part_definition->datum_delete(object_index);
		}
	}
}

bool object_type_update(long object_index)
{
	object_datum const *object = object_get(object_index);
	object_type_definition const *definition = object_type_definition_get(object->object.type);
	short part_index;
	bool awake = false;

	profile_attribute_enter_private(_profile_system_object_types, object->object.type);

	for (part_index = 0; definition->part_definitions[part_index] != NULL; part_index++)
	{
		object_type_definition const *part_definition = definition->part_definitions[part_index];

		if (part_definition->datum_update != NULL && part_definition->datum_update(object_index))
		{
			awake = true;
		}
	}
	profile_attribute_exit_private(_profile_system_object_types, object->object.type);

	return awake;
}

void object_type_export_function_values(long object_index)
{
	object_datum const *object = object_get(object_index);
	object_type_definition const *definition = object_type_definition_get(object->object.type);
	short part_index;

	for (part_index = 0; definition->part_definitions[part_index] != NULL; part_index++)
	{
		object_type_definition const *part_definition = definition->part_definitions[part_index];

		if (part_definition->datum_export_function_values != NULL)
		{
			part_definition->datum_export_function_values(object_index);
		}
	}
}

void object_type_handle_deleted_object(long object_index, long deleted_object_index)
{
	object_datum const *object = object_get(object_index);
	object_type_definition const *definition = object_type_definition_get(object->object.type);
	short part_index;

	for (part_index = 0; definition->part_definitions[part_index] != NULL; part_index++)
	{
		object_type_definition const *part_definition = definition->part_definitions[part_index];

		if (part_definition->handle_deleted_object != NULL)
		{
			part_definition->handle_deleted_object(object_index, deleted_object_index);
		}
	}
}

void object_type_handle_region_destroyed(long object_index, short region_index, unsigned long damage_region_flags)
{
	object_datum const *object = object_get(object_index);
	object_type_definition const *definition = object_type_definition_get(object->object.type);
	short part_index;

	for (part_index = 0; definition->part_definitions[part_index] != NULL; part_index++)
	{
		object_type_definition const *part_definition = definition->part_definitions[part_index];

		if (part_definition->handle_region_destroyed != NULL)
		{
			part_definition->handle_region_destroyed(object_index, region_index, damage_region_flags);
		}
	}
}

bool object_type_handle_parent_destroyed(long object_index)
{
	object_datum const *object = object_get(object_index);
	object_type_definition const *definition = object_type_definition_get(object->object.type);
	short part_index;
	bool handled = false;

	for (part_index = 0; definition->part_definitions[part_index] != NULL; part_index++)
	{
		object_type_definition const *part_definition = definition->part_definitions[part_index];

		if (part_definition->handle_parent_destroyed != NULL && part_definition->handle_parent_destroyed(object_index))
		{
			handled = true;
		}
	}

	return handled;
}

void object_type_preprocess_node_orientations(long object_index, real_orientation *node_orientations)
{
	object_datum const *object = object_get(object_index);
	object_type_definition const *definition = object_type_definition_get(object->object.type);
	short part_index;

	for (part_index = 0; definition->part_definitions[part_index] != NULL; part_index++)
	{
		object_type_definition const *part_definition = definition->part_definitions[part_index];

		if (part_definition->datum_preprocess_node_orientations != NULL)
		{
			part_definition->datum_preprocess_node_orientations(object_index, node_orientations);
		}
	}
}

void object_type_postprocess_node_matrices(long object_index, real_matrix4x3 *node_matrices)
{
	object_datum const *object = object_get(object_index);
	object_type_definition const *definition = object_type_definition_get(object->object.type);
	short part_index;

	for (part_index = 0; definition->part_definitions[part_index] != NULL; part_index++)
	{
		object_type_definition const *part_definition = definition->part_definitions[part_index];

		if (part_definition->datum_postprocess_node_matrices != NULL)
		{
			part_definition->datum_postprocess_node_matrices(object_index, node_matrices);
		}
	}
}

void object_type_reset(long object_index)
{
	object_datum const *object = object_get(object_index);
	object_type_definition const *definition = object_type_definition_get(object->object.type);
	short part_index;

	for (part_index = 0; definition->part_definitions[part_index] != NULL; part_index++)
	{
		object_type_definition const *part_definition = definition->part_definitions[part_index];

		if (part_definition->reset != NULL)
		{
			part_definition->reset(object_index);
		}
	}
}

void object_type_render_debug(long object_index)
{
	object_datum const *object = object_get(object_index);
	object_type_definition const *definition = object_type_definition_get(object->object.type);
	short part_index;

	for (part_index = 0; definition->part_definitions[part_index] != NULL; part_index++)
	{
		object_type_definition const *part_definition = definition->part_definitions[part_index];

		if (part_definition->render_debug != NULL)
		{
			part_definition->render_debug(object_index);
		}
	}

	for (long child_object_index = object->object.first_child_object_index; child_object_index != NONE; child_object_index = object_get(child_object_index)->object.next_object_index)
	{
		object_type_render_debug(child_object_index);
	}
}

void object_type_notify_impulse_sound(long object_index, long sound_definition_index, long impulse_sound_index)
{
	object_datum const *object = object_get(object_index);
	object_type_definition const *definition = object_type_definition_get(object->object.type);
	short part_index;

	for (part_index = 0; definition->part_definitions[part_index] != NULL; part_index++)
	{
		object_type_definition const *part_definition = definition->part_definitions[part_index];

		if (part_definition->notify_impulse_sound != NULL)
		{
			part_definition->notify_impulse_sound(object_index, sound_definition_index, impulse_sound_index);
		}
	}
}
