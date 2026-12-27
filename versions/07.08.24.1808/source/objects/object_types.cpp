/* ---------- headers */

#include "cseries/cseries.h"
#include "objects/object_types.h"

#include "cache/cache_files.h"
#include "creatures/creature_definitions.h"
#include "creatures/creatures.h"
#include "devices/device_controls.h"
#include "devices/device_definitions.h"
#include "devices/device_light_fixtures.h"
#include "devices/device_machines.h"
#include "devices/devices.h"
#include "game/players.h"
#include "items/equipment.h"
#include "items/garbage.h"
#include "items/item_definitions.h"
#include "items/items.h"
#include "items/projectiles.h"
#include "items/weapon_scenario_definitions.h"
#include "items/weapons.h"
#include "objects/crate_definitions.h"
#include "objects/crates.h"
#include "objects/objects.h"
#include "objects/scenery.h"
#include "objects/scenery_definitions.h"
#include "render/render_objects.h"
#include "scenario/scenario.h"
#include "sound/sound_scenery.h"
#include "tag_files/tag_group_tags.h"
#include "units/bipeds.h"
#include "units/unit_animation.h"
#include "units/unit_dialogue.h"
#include "units/units.h"
#include "units/vehicles.h"

#ifdef TAG_BUILD
#include "scenario/scenario_object_definitions.h"
#include "tag_files/tag_files.h"
#endif

#include <stddef.h>

/* ---------- constants */

#define THIS_FILE "..\\objects\\object_types.cpp"

/* ---------- macros */

#define assert_valid_object_type(line, object_type) \
	match_vassert(THIS_FILE, line, (object_type)>=0 && (object_type)<NUMBER_OF_OBJECT_TYPES, \
		csnzprintf(temporary, sizeof(temporary), "#%d isn't a valid object type in [#0,#%d)", object_type, NUMBER_OF_OBJECT_TYPES))

/* ---------- prototypes */

static bool should_render_debug_object(long object_index);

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
	NULL,														/* datum_unplace */
	object_create_children,										/* datum_create_children */
	NULL,														/* datum_delete */
	NULL,														/* datum_update */
	NULL,														/* datum_move */
	NULL,														/* datum_compute_activation */
	object_compute_function_value,								/* datum_compute_function_value */
	NULL,														/* datum_attach_simulation_entity */
	NULL,														/* datum_detach_simulation_entity */
	NULL,														/* handle_deleted_object */
	NULL,														/* handle_deleted_player */
	NULL,														/* handle_region_destroyed */
	NULL,														/* handle_parent_destroyed */
	NULL,														/* datum_fix_transform */
	NULL,														/* datum_preprocess_node_orientations */
	NULL,														/* datum_preprocess_root_node_matrix */
	NULL,														/* datum_postprocess_node_matrices */
	NULL,														/* reset */
	NULL,														/* notify_impulse_sound */
	object_render_debug,										/* render_debug */
#ifdef TAG_BUILD
	NULL,														/* placement_tag_block_definition */
	NULL,														/* palette_tag_block_definition */
	&object_export_functions,									/* export_functions */
#endif
	{ &object_data_definition }									/* part_definitions */
};

object_type_definition unit_data_definition =
{
	"unit",														/* name */
	UNIT_DEFINITION_TAG,										/* group_tag */
	sizeof(unit_datum),											/* game_datum_size */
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
	unit_new,													/* datum_new */
	NULL,														/* datum_place */
	NULL,														/* datum_unplace */
	unit_create_children,										/* datum_create_children */
	unit_delete,												/* datum_delete */
	unit_update,												/* datum_update */
	NULL,														/* datum_move */
	NULL,														/* datum_compute_activation */
	unit_compute_function_value,								/* datum_compute_function_value */
	NULL,														/* datum_attach_simulation_entity */
	unit_detach_simulation_entity,								/* datum_detach_simulation_entity */
	unit_handle_deleted_object,									/* handle_deleted_object */
	unit_handle_deleted_player,									/* handle_deleted_player */
	unit_handle_region_destroyed,								/* handle_region_destroyed */
	NULL,														/* handle_parent_destroyed */
	NULL,														/* datum_fix_transform */
	unit_animation_preprocess_node_orientations,				/* datum_preprocess_node_orientations */
	unit_animation_preprocess_root_node_matrix,					/* datum_preprocess_root_node_matrix */
	unit_animation_postprocess_node_matrices,					/* datum_postprocess_node_matrices */
	NULL,														/* reset */
	unit_notify_impulse_sound,									/* notify_impulse_sound */
	unit_render_debug,											/* render_debug */
#ifdef TAG_BUILD
	NULL,														/* placement_tag_block_definition */
	NULL,														/* palette_tag_block_definition */
	&unit_export_functions,										/* export_functions */
#endif
	{ &object_data_definition, &unit_data_definition }			/* part_definitions */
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
	NULL,														/* datum_unplace */
	NULL,														/* datum_create_children */
	biped_delete,												/* datum_delete */
	biped_update,												/* datum_update */
	biped_move,													/* datum_move */
	NULL,														/* datum_compute_activation */
	biped_compute_function_value,								/* datum_compute_function_value */
	NULL,														/* datum_attach_simulation_entity */
	NULL,														/* datum_detach_simulation_entity */
	biped_handle_deleted_object,								/* handle_deleted_object */
	NULL,														/* handle_deleted_player */
	NULL,														/* handle_region_destroyed */
	NULL,														/* handle_parent_destroyed */
	biped_fix_transform,										/* datum_fix_transform */
	NULL,														/* datum_preprocess_node_orientations */
	NULL,														/* datum_preprocess_root_node_matrix */
	NULL,														/* datum_postprocess_node_matrices */
	biped_reset,												/* reset */
	NULL,														/* notify_impulse_sound */
	biped_render_debug,											/* render_debug */
#ifdef TAG_BUILD
	&scenario_biped_block,										/* placement_tag_block_definition */
	&scenario_biped_palette_block,								/* palette_tag_block_definition */
	&biped_export_functions,									/* export_functions */
#endif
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
	NULL,														/* datum_unplace */
	NULL,														/* datum_create_children */
	NULL,														/* datum_delete */
	vehicle_update,												/* datum_update */
	NULL,														/* datum_move */
	NULL,														/* datum_compute_activation */
	vehicle_compute_function_value,								/* datum_compute_function_value */
	NULL,														/* datum_attach_simulation_entity */
	NULL,														/* datum_detach_simulation_entity */
	NULL,														/* handle_deleted_object */
	NULL,														/* handle_deleted_player */
	NULL,														/* handle_region_destroyed */
	NULL,														/* handle_parent_destroyed */
	NULL,														/* datum_fix_transform */
	vehicle_preprocess_node_orientations,						/* datum_preprocess_node_orientations */
	NULL,														/* datum_preprocess_root_node_matrix */
	NULL,														/* datum_postprocess_node_matrices */
	vehicle_reset,												/* reset */
	NULL,														/* notify_impulse_sound */
	vehicle_render_debug,										/* render_debug */
#ifdef TAG_BUILD
	&scenario_vehicle_block,									/* placement_tag_block_definition */
	&scenario_vehicle_palette_block,							/* palette_tag_block_definition */
	&vehicle_export_functions,									/* export_functions */
#endif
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
	item_initialize_for_new_structure_bsp,						/* datum_initialize_for_new_structure_bsp */
	NULL,														/* datum_dispose_from_old_structure_bsp */
	NULL,														/* datum_adjust_placement */
	item_new,													/* datum_new */
	NULL,														/* datum_place */
	NULL,														/* datum_unplace */
	NULL,														/* datum_create_children */
	NULL,														/* datum_delete */
	item_update,												/* datum_update */
	NULL,														/* datum_move */
	NULL,														/* datum_compute_activation */
	NULL,														/* datum_compute_function_value */
	NULL,														/* datum_attach_simulation_entity */
	NULL,														/* datum_detach_simulation_entity */
	NULL,														/* handle_deleted_object */
	NULL,														/* handle_deleted_player */
	NULL,														/* handle_region_destroyed */
	NULL,														/* handle_parent_destroyed */
	NULL,														/* datum_fix_transform */
	NULL,														/* datum_preprocess_node_orientations */
	NULL,														/* datum_preprocess_root_node_matrix */
	NULL,														/* datum_postprocess_node_matrices */
	NULL,														/* reset */
	NULL,														/* notify_impulse_sound */
	NULL,														/* render_debug */
#ifdef TAG_BUILD
	NULL,														/* placement_tag_block_definition */
	NULL,														/* palette_tag_block_definition */
	NULL,														/* export_functions */
#endif
	{ &object_data_definition, &item_data_definition }			/* part_definitions */
};

object_type_definition weapon_data_definition =
{
	"weapon",													/* name */
	WEAPON_DEFINITION_TAG,										/* group_tag */
	sizeof(weapon_datum),										/* game_datum_size */
	offsetof(scenario, weapons),								/* placement_tag_block_offset */
	offsetof(scenario, weapon_palette),							/* palette_tag_block_offset */
	sizeof(s_scenario_weapon),									/* placement_tag_block_element_size */
	NULL,														/* initialize */
	NULL,														/* dispose */
	NULL,														/* initialize_for_new_map */
	NULL,														/* dispose_from_old_map */
	NULL,														/* datum_initialize_for_new_structure_bsp */
	NULL,														/* datum_dispose_from_old_structure_bsp */
	NULL,														/* datum_adjust_placement */
	weapon_new,													/* datum_new */
	(object_type_place_function)weapon_place,					/* datum_place */
	NULL,														/* datum_unplace */
	NULL,														/* datum_create_children */
	NULL,														/* datum_delete */
	weapon_update,												/* datum_update */
	NULL,														/* datum_move */
	NULL,														/* datum_compute_activation */
	weapon_compute_function_value,								/* datum_compute_function_value */
	NULL,														/* datum_attach_simulation_entity */
	NULL,														/* datum_detach_simulation_entity */
	NULL,														/* handle_deleted_object */
	NULL,														/* handle_deleted_player */
	NULL,														/* handle_region_destroyed */
	NULL,														/* handle_parent_destroyed */
	NULL,														/* datum_fix_transform */
	NULL,														/* datum_preprocess_node_orientations */
	NULL,														/* datum_preprocess_root_node_matrix */
	NULL,														/* datum_postprocess_node_matrices */
	NULL,														/* reset */
	NULL,														/* notify_impulse_sound */
	NULL,														/* render_debug */
#ifdef TAG_BUILD
	&scenario_weapon_block,										/* placement_tag_block_definition */
	&scenario_weapon_palette_block,								/* palette_tag_block_definition */
	&weapon_export_functions,									/* export_functions */
#endif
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
	NULL,														/* datum_unplace */
	NULL,														/* datum_create_children */
	NULL,														/* datum_delete */
	NULL,														/* datum_update */
	NULL,														/* datum_move */
	NULL,														/* datum_compute_activation */
	NULL,														/* datum_compute_function_value */
	NULL,														/* datum_attach_simulation_entity */
	NULL,														/* datum_detach_simulation_entity */
	NULL,														/* handle_deleted_object */
	NULL,														/* handle_deleted_player */
	NULL,														/* handle_region_destroyed */
	NULL,														/* handle_parent_destroyed */
	NULL,														/* datum_fix_transform */
	NULL,														/* datum_preprocess_node_orientations */
	NULL,														/* datum_preprocess_root_node_matrix */
	NULL,														/* datum_postprocess_node_matrices */
	NULL,														/* reset */
	NULL,														/* notify_impulse_sound */
	NULL,														/* render_debug */
#ifdef TAG_BUILD
	&scenario_equipment_block,									/* placement_tag_block_definition */
	&scenario_equipment_palette_block,							/* palette_tag_block_definition */
	NULL,														/* export_functions */
#endif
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
	NULL,														/* datum_unplace */
	NULL,														/* datum_create_children */
	NULL,														/* datum_delete */
	NULL,														/* datum_update */
	NULL,														/* datum_move */
	NULL,														/* datum_compute_activation */
	NULL,														/* datum_compute_function_value */
	NULL,														/* datum_attach_simulation_entity */
	NULL,														/* datum_detach_simulation_entity */
	NULL,														/* handle_deleted_object */
	NULL,														/* handle_deleted_player */
	NULL,														/* handle_region_destroyed */
	NULL,														/* handle_parent_destroyed */
	NULL,														/* datum_fix_transform */
	NULL,														/* datum_preprocess_node_orientations */
	NULL,														/* datum_preprocess_root_node_matrix */
	NULL,														/* datum_postprocess_node_matrices */
	NULL,														/* reset */
	NULL,														/* notify_impulse_sound */
	NULL,														/* render_debug */
#ifdef TAG_BUILD
	NULL,														/* placement_tag_block_definition */
	NULL,														/* palette_tag_block_definition */
	NULL,														/* export_functions */
#endif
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
	NULL,														/* datum_unplace */
	NULL,														/* datum_create_children */
	NULL,														/* datum_delete */
	projectile_update,											/* datum_update */
	NULL,														/* datum_move */
	NULL,														/* datum_compute_activation */
	projectile_compute_function_value,							/* datum_compute_function_value */
	NULL,														/* datum_attach_simulation_entity */
	NULL,														/* datum_detach_simulation_entity */
	projectile_handle_deleted_object,							/* handle_deleted_object */
	NULL,														/* handle_deleted_player */
	NULL,														/* handle_region_destroyed */
	projectile_handle_parent_destroyed,							/* handle_parent_destroyed */
	NULL,														/* datum_fix_transform */
	NULL,														/* datum_preprocess_node_orientations */
	NULL,														/* datum_preprocess_root_node_matrix */
	NULL,														/* datum_postprocess_node_matrices */
	NULL,														/* reset */
	NULL,														/* notify_impulse_sound */
	NULL,														/* render_debug */
#ifdef TAG_BUILD
	NULL,														/* placement_tag_block_definition */
	NULL,														/* palette_tag_block_definition */
	&projectile_export_functions,								/* export_functions */
#endif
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
	NULL,														/* initialize */
	NULL,														/* dispose */
	NULL,														/* initialize_for_new_map */
	NULL,														/* dispose_from_old_map */
	scenery_initialize_for_new_structure_bsp,					/* datum_initialize_for_new_structure_bsp */
	NULL,														/* datum_dispose_from_old_structure_bsp */
	NULL,														/* datum_adjust_placement */
	scenery_new,												/* datum_new */
	(object_type_place_function)scenery_place,					/* datum_place */
	NULL,														/* datum_unplace */
	NULL,														/* datum_create_children */
	scenery_delete,												/* datum_delete */
	scenery_update,												/* datum_update */
	NULL,														/* datum_move */
	NULL,														/* datum_compute_activation */
	NULL,														/* datum_compute_function_value */
	NULL,														/* datum_attach_simulation_entity */
	NULL,														/* datum_detach_simulation_entity */
	NULL,														/* handle_deleted_object */
	NULL,														/* handle_deleted_player */
	NULL,														/* handle_region_destroyed */
	NULL,														/* handle_parent_destroyed */
	NULL,														/* datum_fix_transform */
	NULL,														/* datum_preprocess_node_orientations */
	scenery_preprocess_root_node_matrix,						/* datum_preprocess_root_node_matrix */
	NULL,														/* datum_postprocess_node_matrices */
	NULL,														/* reset */
	NULL,														/* notify_impulse_sound */
	NULL,														/* render_debug */
#ifdef TAG_BUILD
	&scenario_scenery_block,									/* placement_tag_block_definition */
	&scenario_scenery_palette_block,							/* palette_tag_block_definition */
	NULL,														/* export_functions */
#endif
	{ &object_data_definition, &scenery_data_definition }		/* part_definitions */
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
	(object_type_place_function)sound_scenery_place,			/* datum_place */
	NULL,														/* datum_unplace */
	NULL,														/* datum_create_children */
	NULL,														/* datum_delete */
	NULL,														/* datum_update */
	NULL,														/* datum_move */
	NULL,														/* datum_compute_activation */
	NULL,														/* datum_compute_function_value */
	NULL,														/* datum_attach_simulation_entity */
	NULL,														/* datum_detach_simulation_entity */
	NULL,														/* handle_deleted_object */
	NULL,														/* handle_deleted_player */
	NULL,														/* handle_region_destroyed */
	NULL,														/* handle_parent_destroyed */
	NULL,														/* datum_fix_transform */
	NULL,														/* datum_preprocess_node_orientations */
	NULL,														/* datum_preprocess_root_node_matrix */
	NULL,														/* datum_postprocess_node_matrices */
	NULL,														/* reset */
	NULL,														/* notify_impulse_sound */
	sound_scenery_render_debug,									/* render_debug */
#ifdef TAG_BUILD
	&scenario_sound_scenery_block,								/* placement_tag_block_definition */
	&scenario_sound_scenery_palette_block,						/* palette_tag_block_definition */
	NULL,														/* export_functions */
#endif
	{ &object_data_definition, &sound_scenery_data_definition }	/* part_definitions */
};

object_type_definition crate_data_definition =
{
	"crate",													/* name */
	CRATE_DEFINITION_TAG,										/* group_tag */
	sizeof(crate_datum),										/* game_datum_size */
	offsetof(scenario, crates),									/* placement_tag_block_offset */
	offsetof(scenario, crate_palette),							/* palette_tag_block_offset */
	sizeof(s_scenario_crate),									/* placement_tag_block_element_size */
	NULL,														/* initialize */
	NULL,														/* dispose */
	NULL,														/* initialize_for_new_map */
	NULL,														/* dispose_from_old_map */
	NULL,														/* datum_initialize_for_new_structure_bsp */
	NULL,														/* datum_dispose_from_old_structure_bsp */
	NULL,														/* datum_adjust_placement */
	crate_new,													/* datum_new */
	NULL,														/* datum_place */
	NULL,														/* datum_unplace */
	NULL,														/* datum_create_children */
	NULL,														/* datum_delete */
	crate_update,												/* datum_update */
	NULL,														/* datum_move */
	NULL,														/* datum_compute_activation */
	crate_compute_function_value,								/* datum_compute_function_value */
	NULL,														/* datum_attach_simulation_entity */
	NULL,														/* datum_detach_simulation_entity */
	NULL,														/* handle_deleted_object */
	NULL,														/* handle_deleted_player */
	NULL,														/* handle_region_destroyed */
	NULL,														/* handle_parent_destroyed */
	NULL,														/* datum_fix_transform */
	NULL,														/* datum_preprocess_node_orientations */
	NULL,														/* datum_preprocess_root_node_matrix */
	NULL,														/* datum_postprocess_node_matrices */
	NULL,														/* reset */
	NULL,														/* notify_impulse_sound */
	NULL,														/* render_debug */
#ifdef TAG_BUILD
	&scenario_crate_block,										/* placement_tag_block_definition */
	&scenario_crate_palette_block,								/* palette_tag_block_definition */
	&crate_export_functions,									/* export_functions */
#endif
	{ &object_data_definition, &crate_data_definition }			/* part_definitions */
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
	(object_type_place_function)device_place,					/* datum_place */
	device_unplace,												/* datum_unplace */
	NULL,														/* datum_create_children */
	device_delete,												/* datum_delete */
	device_update,												/* datum_update */
	NULL,														/* datum_move */
	NULL,														/* datum_compute_activation */
	device_compute_function_value,								/* datum_compute_function_value */
	NULL,														/* datum_attach_simulation_entity */
	NULL,														/* datum_detach_simulation_entity */
	NULL,														/* handle_deleted_object */
	NULL,														/* handle_deleted_player */
	NULL,														/* handle_region_destroyed */
	NULL,														/* handle_parent_destroyed */
	NULL,														/* datum_fix_transform */
	device_preprocess_node_orientations,						/* datum_preprocess_node_orientations */
	NULL,														/* datum_preprocess_root_node_matrix */
	NULL,														/* datum_postprocess_node_matrices */
	NULL,														/* reset */
	NULL,														/* notify_impulse_sound */
	device_render_debug,										/* render_debug */
#ifdef TAG_BUILD
	NULL,														/* placement_tag_block_definition */
	NULL,														/* palette_tag_block_definition */
	&device_export_functions,									/* export_functions */
#endif
	{ &object_data_definition, &device_data_definition }		/* part_definitions */
};

object_type_definition machine_data_definition =
{
	"machine",													/* name */
	MACHINE_DEFINITION_TAG,										/* group_tag */
	sizeof(machine_datum),										/* game_datum_size */
	offsetof(scenario, machines),								/* placement_tag_block_offset */
	offsetof(scenario, machine_palette),						/* palette_tag_block_offset */
	sizeof(s_scenario_machine),									/* placement_tag_block_element_size */
	NULL,														/* initialize */
	NULL,														/* dispose */
	NULL,														/* initialize_for_new_map */
	NULL,														/* dispose_from_old_map */
	NULL,														/* datum_initialize_for_new_structure_bsp */
	NULL,														/* datum_dispose_from_old_structure_bsp */
	NULL,														/* datum_adjust_placement */
	machine_new,												/* datum_new */
	(object_type_place_function)machine_place,					/* datum_place */
	NULL,														/* datum_unplace */
	NULL,														/* datum_create_children */
	machine_delete,												/* datum_delete */
	machine_update,												/* datum_update */
	NULL,														/* datum_move */
	machine_compute_activation,									/* datum_compute_activation */
	machine_compute_function_value,								/* datum_compute_function_value */
	NULL,														/* datum_attach_simulation_entity */
	NULL,														/* datum_detach_simulation_entity */
	NULL,														/* handle_deleted_object */
	NULL,														/* handle_deleted_player */
	NULL,														/* handle_region_destroyed */
	NULL,														/* handle_parent_destroyed */
	NULL,														/* datum_fix_transform */
	NULL,														/* datum_preprocess_node_orientations */
	NULL,														/* datum_preprocess_root_node_matrix */
	NULL,														/* datum_postprocess_node_matrices */
	NULL,														/* reset */
	NULL,														/* notify_impulse_sound */
	machine_render_debug,										/* render_debug */
#ifdef TAG_BUILD
	&scenario_machine_block,									/* placement_tag_block_definition */
	&scenario_machine_palette_block,							/* palette_tag_block_definition */
	NULL,														/* export_functions */
#endif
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
	NULL,														/* initialize */
	NULL,														/* dispose */
	NULL,														/* initialize_for_new_map */
	NULL,														/* dispose_from_old_map */
	NULL,														/* datum_initialize_for_new_structure_bsp */
	NULL,														/* datum_dispose_from_old_structure_bsp */
	NULL,														/* datum_adjust_placement */
	NULL,														/* datum_new */
	(object_type_place_function)control_place,					/* datum_place */
	NULL,														/* datum_unplace */
	NULL,														/* datum_create_children */
	NULL,														/* datum_delete */
	NULL,														/* datum_update */
	NULL,														/* datum_move */
	NULL,														/* datum_compute_activation */
	NULL,														/* datum_compute_function_value */
	NULL,														/* datum_attach_simulation_entity */
	NULL,														/* datum_detach_simulation_entity */
	NULL,														/* handle_deleted_object */
	NULL,														/* handle_deleted_player */
	NULL,														/* handle_region_destroyed */
	NULL,														/* handle_parent_destroyed */
	NULL,														/* datum_fix_transform */
	NULL,														/* datum_preprocess_node_orientations */
	NULL,														/* datum_preprocess_root_node_matrix */
	NULL,														/* datum_postprocess_node_matrices */
	NULL,														/* reset */
	NULL,														/* notify_impulse_sound */
	NULL,														/* render_debug */
#ifdef TAG_BUILD
	&scenario_control_block,									/* placement_tag_block_definition */
	&scenario_control_palette_block,							/* palette_tag_block_definition */
	NULL,														/* export_functions */
#endif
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
	NULL,														/* initialize */
	NULL,														/* dispose */
	NULL,														/* initialize_for_new_map */
	NULL,														/* dispose_from_old_map */
	NULL,														/* datum_initialize_for_new_structure_bsp */
	NULL,														/* datum_dispose_from_old_structure_bsp */
	NULL,														/* datum_adjust_placement */
	NULL,														/* datum_new */
	(object_type_place_function)light_fixture_place,			/* datum_place */
	NULL,														/* datum_unplace */
	NULL,														/* datum_create_children */
	NULL,														/* datum_delete */
	NULL,														/* datum_update */
	NULL,														/* datum_move */
	NULL,														/* datum_compute_activation */
	NULL,														/* datum_compute_function_value */
	NULL,														/* datum_attach_simulation_entity */
	NULL,														/* datum_detach_simulation_entity */
	NULL,														/* handle_deleted_object */
	NULL,														/* handle_deleted_player */
	NULL,														/* handle_region_destroyed */
	NULL,														/* handle_parent_destroyed */
	NULL,														/* datum_fix_transform */
	NULL,														/* datum_preprocess_node_orientations */
	NULL,														/* datum_preprocess_root_node_matrix */
	NULL,														/* datum_postprocess_node_matrices */
	NULL,														/* reset */
	NULL,														/* notify_impulse_sound */
	NULL,														/* render_debug */
#ifdef TAG_BUILD
	&scenario_light_fixture_block,								/* placement_tag_block_definition */
	&scenario_light_fixture_palette_block,						/* palette_tag_block_definition */
	NULL,														/* export_functions */
#endif
	{ &object_data_definition, &device_data_definition, &light_fixture_data_definition }	/* part_definitions */
};

object_type_definition creature_data_definition =
{
	"creature",													/* name */
	CREATURE_DEFINITION_TAG,									/* group_tag */
	sizeof(creature_datum),										/* game_datum_size */
	offsetof(scenario, creatures),								/* placement_tag_block_offset */
	offsetof(scenario, creature_palette),						/* palette_tag_block_offset */
	sizeof(s_scenario_creature),								/* placement_tag_block_element_size */
	NULL,														/* initialize */
	NULL,														/* dispose */
	NULL,														/* initialize_for_new_map */
	NULL,														/* dispose_from_old_map */
	NULL,														/* datum_initialize_for_new_structure_bsp */
	NULL,														/* datum_dispose_from_old_structure_bsp */
	NULL,														/* datum_adjust_placement */
	creature_new,												/* datum_new */
	NULL,														/* datum_place */
	NULL,														/* datum_unplace */
	NULL,														/* datum_create_children */
	NULL,														/* datum_delete */
	creature_update,											/* datum_update */
	creature_move,												/* datum_move */
	NULL,														/* datum_compute_activation */
	NULL,														/* datum_compute_function_value */
	NULL,														/* datum_attach_simulation_entity */
	NULL,														/* datum_detach_simulation_entity */
	NULL,														/* handle_deleted_object */
	NULL,														/* handle_deleted_player */
	NULL,														/* handle_region_destroyed */
	NULL,														/* handle_parent_destroyed */
	NULL,														/* datum_fix_transform */
	NULL,														/* datum_preprocess_node_orientations */
	NULL,														/* datum_preprocess_root_node_matrix */
	NULL,														/* datum_postprocess_node_matrices */
	NULL,														/* reset */
	NULL,														/* notify_impulse_sound */
	creature_render_debug,										/* render_debug */
#ifdef TAG_BUILD
	&scenario_creature_block,									/* placement_tag_block_definition */
	&scenario_creature_palette_block,							/* palette_tag_block_definition */
	NULL,														/* export_functions */
#endif
	{ &object_data_definition, &creature_data_definition }		/* part_definitions */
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
	&sound_scenery_data_definition,
	&crate_data_definition,
	&creature_data_definition
};

long debug_object_index = NONE;
object_type_definition *first_object_type_definition;
long debug_objects_type_mask;
bool debug_objects_player_only;

/* ---------- code */

object_type_definition *object_type_definition_get(e_object_type object_type)
{
	assert_valid_object_type(989, object_type);
	match_assert(THIS_FILE, 990, object_type_definitions[object_type]);
	match_assert(THIS_FILE, 991, object_type_definitions[object_type]->group_tag);

	return object_type_definitions[object_type];
}

char const *object_type_get_name(e_object_type object_type)
{
	assert_valid_object_type(1000, object_type);
	match_assert(THIS_FILE, 1001, object_type_definitions[object_type]);

	return object_type_definitions[object_type]->name;
}

void object_type_get_placement_tag_block(e_object_type object_type, long *tag_block_offset, long *tag_block_element_size)
{
	assert_valid_object_type(1012, object_type);
	match_assert(THIS_FILE, 1013, object_type_definitions[object_type]);
	match_assert(THIS_FILE, 1015, tag_block_offset);
	match_assert(THIS_FILE, 1016, tag_block_element_size);

	*tag_block_offset = object_type_definitions[object_type]->placement_tag_block_offset;
	*tag_block_element_size = object_type_definitions[object_type]->placement_tag_block_element_size;
}

long object_type_get_palette_tag_block_offset(e_object_type object_type)
{
	assert_valid_object_type(1027, object_type);
	match_assert(THIS_FILE, 1028, object_type_definitions[object_type]);

	return object_type_definitions[object_type]->palette_tag_block_offset;
}

short object_type_get_datum_size(e_object_type object_type)
{
	assert_valid_object_type(1037, object_type);
	match_assert(THIS_FILE, 1038, object_type_definitions[object_type]);

	return object_type_definitions[object_type]->game_datum_size;
}

short object_types_get_maximum_datum_size(void)
{
	short maximum_size = 0;
	for (e_object_type object_type = _object_type_first; object_type < k_object_types_count; object_type++)
	{
		maximum_size = _tmpl_MAX<short>(object_type_get_datum_size(object_type), maximum_size);
	}

	return maximum_size;
}

e_object_type object_type_from_group_tag(unsigned long group_tag)
{
	e_object_type result_object_type = _object_type_none;
	for (e_object_type object_type = _object_type_first; object_type < k_object_types_count; object_type++)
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

e_object_type object_type_from_definition_index(long definition_index)
{
	unsigned long definition_group_tag = tag_get_group_tag(definition_index);

	return object_type_from_group_tag(definition_group_tag);
}

void object_types_initialize(void)
{
	object_type_definition **reference = &first_object_type_definition;

	for (e_object_type object_type = _object_type_first; object_type < k_object_types_count; object_type++)
	{
		object_type_definition *definition = object_type_definition_get(object_type);

		match_assert(THIS_FILE, 1094, !definition->next);

		*reference = definition;
		reference = &definition->next;

		for (short child_index = 0; child_index < NUMBEROF(definition->part_definitions); child_index++)
		{
			object_type_definition *child_definition = definition->part_definitions[child_index];

			if (child_definition == NULL)
			{
				break;
			}
			else if (child_definition->next == NULL)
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
	object_type_definition const *definition = object_type_definition_get(object->object.object_identifier.get_type());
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
	object_type_definition const *definition = object_type_definition_get(object->object.object_identifier.get_type());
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

void object_type_adjust_placement(object_placement_data *data)
{
	e_object_type object_type = object_type_from_definition_index(data->definition_index);
	object_type_definition const *definition = object_type_definition_get(object_type);
	short part_index;

	for (part_index = 0; definition->part_definitions[part_index] != NULL; part_index++)
	{
		object_type_definition const *part_definition = definition->part_definitions[part_index];
		if (part_definition->datum_adjust_placement != NULL)
		{
			part_definition->datum_adjust_placement(data);
		}
	}
}

bool object_type_new(long object_index, object_placement_data *data, bool *out_of_memory)
{
	object_datum *object = object_get(object_index);
	object_type_definition const *definition = object_type_definition_get(object->object.object_identifier.get_type());
	bool success;
	short part_index;

	success = true;

	for (part_index = 0; definition->part_definitions[part_index] != NULL; part_index++)
	{
		object_type_definition const *part_definition = definition->part_definitions[part_index];
		if (part_definition->datum_new != NULL)
		{
			success = success && part_definition->datum_new(object_index, data, out_of_memory);
		}
	}

	return success;
}

void object_type_place(long object_index, s_scenario_object *scenario_object)
{
	object_datum const *object = object_get(object_index);
	object_type_definition const *definition = object_type_definition_get(object->object.object_identifier.get_type());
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

void object_type_unplace(long object_index)
{
	object_datum const *object = object_get(object_index);
	object_type_definition const *definition = object_type_definition_get(object->object.object_identifier.get_type());
	short part_index;

	for (part_index = 0; definition->part_definitions[part_index] != NULL; part_index++)
	{
		object_type_definition const *part_definition = definition->part_definitions[part_index];
		if (part_definition->datum_unplace != NULL)
		{
			part_definition->datum_unplace(object_index);
		}
	}
}

void object_type_create_children(long object_index)
{
	object_datum const *object = object_get(object_index);
	object_type_definition const *definition = object_type_definition_get(object->object.object_identifier.get_type());
	short part_index;

	for (part_index = 0; definition->part_definitions[part_index] != NULL; part_index++)
	{
		object_type_definition const *part_definition = definition->part_definitions[part_index];
		if (part_definition->datum_create_children != NULL)
		{
			part_definition->datum_create_children(object_index);
		}
	}
}

void object_type_delete(long object_index)
{
	object_datum *object = object_get(object_index);
	object_type_definition const *definition = object_type_definition_get(object->object.object_identifier.get_type());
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
	object_type_definition const *definition = object_type_definition_get(object->object.object_identifier.get_type());
	short part_index;
	bool awake = false;

	for (part_index = 0; definition->part_definitions[part_index] != NULL; part_index++)
	{
		object_type_definition const *part_definition = definition->part_definitions[part_index];
		if (part_definition->datum_update != NULL)
		{
			awake |= part_definition->datum_update(object_index);
		}
	}

	return awake;
}

void object_type_move(long object_index)
{
	object_datum const *object = object_get(object_index);
	object_type_definition const *definition = object_type_definition_get(object->object.object_identifier.get_type());

	for (long part_index = 0; definition->part_definitions[part_index] != NULL; part_index++)
	{
		object_type_definition const *part_definition = definition->part_definitions[part_index];
		if (part_definition->datum_move != NULL)
		{
			part_definition->datum_move(object_index);
		}
	}
}

bool object_type_compute_activation(long object_index, unsigned long const *cluster_activation, bool *out_active)
{
	object_datum const *object = object_get(object_index);
	object_type_definition const *definition = object_type_definition_get(object->object.object_identifier.get_type());
	bool computed;

	computed = false;

	match_assert(THIS_FILE, 1374, out_active);

	for (long part_index = 0; !computed && definition->part_definitions[part_index] != NULL; part_index++)
	{
		object_type_definition const *part_definition = definition->part_definitions[part_index];
		if (part_definition->datum_compute_activation != NULL)
		{
			computed = part_definition->datum_compute_activation(object_index, cluster_activation, out_active);
		}
	}

	return computed;
}

bool object_type_compute_function_value(long object_index, string_id function, real *value, bool *active)
{
	object_datum const *object = object_get(object_index);
	object_type_definition const *definition = object_type_definition_get(object->object.object_identifier.get_type());
	bool exists;

	exists = false;
	*value = 0.0f;
	*active = false;

	for (long part_index = 0; !exists && definition->part_definitions[part_index] != NULL; part_index++)
	{
		object_type_definition const *part_definition = definition->part_definitions[part_index];
		if (part_definition->datum_compute_function_value != NULL)
		{
			exists = part_definition->datum_compute_function_value(object_index, function, value, active);
		}
	}

	if (!exists)
	{
		*value = 0.0f;
		*active = false;
	}

	return exists;
}

void object_type_attach_simulation_entity(long object_index)
{
	object_datum const *object = object_get(object_index);
	object_type_definition const *definition = object_type_definition_get(object->object.object_identifier.get_type());
	short part_index;

	match_assert(THIS_FILE, 1428, object->object.simulation_entity_index!=NONE);

	for (part_index = 0; definition->part_definitions[part_index] != NULL; part_index++)
	{
		object_type_definition const *part_definition = definition->part_definitions[part_index];
		if (part_definition->datum_attach_simulation_entity != NULL)
		{
			part_definition->datum_attach_simulation_entity(object_index);
		}
	}
}

void object_type_detach_simulation_entity(long object_index)
{
	object_datum const *object = object_get(object_index);
	object_type_definition const *definition = object_type_definition_get(object->object.object_identifier.get_type());
	short part_index;

	match_assert(THIS_FILE, 1450, object->object.simulation_entity_index!=NONE);

	for (part_index = 0; definition->part_definitions[part_index] != NULL; part_index++)
	{
		object_type_definition const *part_definition = definition->part_definitions[part_index];
		if (part_definition->datum_detach_simulation_entity != NULL)
		{
			part_definition->datum_detach_simulation_entity(object_index);
		}
	}
}

void object_type_handle_deleted_object(long object_index, long deleted_object_index)
{
	object_datum const *object = object_get(object_index);
	object_type_definition const *definition = object_type_definition_get(object->object.object_identifier.get_type());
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

void object_type_handle_deleted_player(long object_index, long deleted_player_index)
{
	object_datum const *object = object_get(object_index);
	object_type_definition const *definition = object_type_definition_get(object->object.object_identifier.get_type());
	short part_index;

	for (part_index = 0; definition->part_definitions[part_index] != NULL; part_index++)
	{
		object_type_definition const *part_definition = definition->part_definitions[part_index];
		if (part_definition->handle_deleted_player != NULL)
		{
			part_definition->handle_deleted_player(object_index, deleted_player_index);
		}
	}
}

void object_type_handle_region_destroyed(long object_index, short region_index, unsigned long damage_region_flags)
{
	object_datum const *object = object_get(object_index);
	object_type_definition const *definition = object_type_definition_get(object->object.object_identifier.get_type());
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
	object_type_definition const *definition = object_type_definition_get(object->object.object_identifier.get_type());
	short part_index;
	bool handled;

	handled = false;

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

void object_type_preprocess_node_orientations(long object_index, c_static_flags<MAXIMUM_NODES_PER_MODEL> const *node_mask, long node_orientation_count, real_orientation *node_orientations)
{
	object_datum const *object = object_get(object_index);
	object_type_definition const *definition = object_type_definition_get(object->object.object_identifier.get_type());
	short part_index;

	for (part_index = 0; definition->part_definitions[part_index] != NULL; part_index++)
	{
		object_type_definition const *part_definition = definition->part_definitions[part_index];
		if (part_definition->datum_preprocess_node_orientations != NULL)
		{
			part_definition->datum_preprocess_node_orientations(object_index, node_mask, node_orientation_count, node_orientations);
		}
	}
}

void object_type_preprocess_root_node_matrix(long object_index, real_matrix4x3 *node_matrix)
{
	object_datum const *object = object_get(object_index);
	object_type_definition const *definition = object_type_definition_get(object->object.object_identifier.get_type());
	short part_index;

	for (part_index = 0; definition->part_definitions[part_index] != NULL; part_index++)
	{
		object_type_definition const *part_definition = definition->part_definitions[part_index];
		if (part_definition->datum_preprocess_root_node_matrix != NULL)
		{
			part_definition->datum_preprocess_root_node_matrix(object_index, node_matrix);
		}
	}
}

void object_type_postprocess_node_matrices(long object_index, long node_matrices_count, real_matrix4x3 *node_matrices)
{
	object_datum const *object = object_get(object_index);
	object_type_definition const *definition = object_type_definition_get(object->object.object_identifier.get_type());
	short part_index;

	for (part_index = 0; definition->part_definitions[part_index] != NULL; part_index++)
	{
		object_type_definition const *part_definition = definition->part_definitions[part_index];
		if (part_definition->datum_postprocess_node_matrices != NULL)
		{
			part_definition->datum_postprocess_node_matrices(object_index, node_matrices_count, node_matrices);
		}
	}
}

void object_type_reset(long object_index)
{
	object_datum const *object = object_get(object_index);
	object_type_definition const *definition = object_type_definition_get(object->object.object_identifier.get_type());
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

void object_type_render_debug(long object_index, short flags)
{
	if (should_render_debug_object(object_index))
	{
		object_datum const *object = object_get(object_index);
		object_type_definition const *definition = object_type_definition_get(object->object.object_identifier.get_type());
		short part_index;

		for (part_index = 0; definition->part_definitions[part_index] != NULL; part_index++)
		{
			object_type_definition const *part_definition = definition->part_definitions[part_index];
			if (part_definition->render_debug != NULL && (!debug_objects_player_only || player_index_from_unit_index(object_index) != NONE))
			{
				part_definition->render_debug(object_index);
			}
		}

		for (long child_object_index = object->object.first_child_object_index; child_object_index != NONE; child_object_index = object_get(child_object_index)->object.next_object_index)
		{
			object_type_render_debug(child_object_index, flags);
		}
	}
}

static bool should_render_debug_object(long object_index)
{
	bool should_render = false;

	if (debug_object_index == NONE)
	{
		if (debug_objects_type_mask == 0 || TEST_BIT(debug_objects_type_mask, object_get_type(object_index)))
		{
			bool first_person_only;

			render_object_should_be_visible(object_index, &first_person_only);
			if (!first_person_only)
			{
				should_render = true;
			}
		}
	}
	else if (object_index == debug_object_index)
	{
		should_render = true;
	}

	return should_render;
}

void object_type_notify_impulse_sound(long object_index, long sound_definition_index, long impulse_sound_index)
{
	object_datum const *object = object_get(object_index);
	object_type_definition const *definition = object_type_definition_get(object->object.object_identifier.get_type());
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

void object_type_fix_transform(long object_index, real_point3d *position, real_vector3d *forward, real_vector3d *up)
{
	object_datum const *object = object_get(object_index);
	object_type_definition const *definition = object_type_definition_get(object->object.object_identifier.get_type());

	for (long part_index = 0; definition->part_definitions[part_index] != NULL; part_index++)
	{
		object_type_definition const *part_definition = definition->part_definitions[part_index];
		if (part_definition->datum_fix_transform != NULL)
		{
			part_definition->datum_fix_transform(object_index, position, forward, up);
		}
	}
}

e_object_type object_type_search_from_name(char const *tag_name)
{
	e_object_type object_type = _object_type_none;

#ifdef TAG_BUILD
	unsigned long const table[] =
	{
		LIGHT_FIXTURE_DEFINITION_TAG,
		DEVICE_DEFINITION_TAG,
		CONTROL_DEFINITION_TAG,
		MACHINE_DEFINITION_TAG,
		SOUND_SCENERY_DEFINITION_TAG
	};

	for (unsigned long group_index = 0; group_index < NUMBEROF(table); group_index++)
	{
		unsigned long group_tag = table[group_index];

		if (tag_exists(group_tag, tag_name))
		{
			object_type = object_type_from_group_tag(group_tag);
			match_assert(THIS_FILE, 1778, object_type != _object_type_none);
		}
	}
#endif

	if (object_type == _object_type_none)
	{
		object_type = _object_type_scenery;
	}

	return object_type;
}
