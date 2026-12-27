/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai_orders.h"
#include "ai/ai_scenario_definitions.h"
#include "ai/cs_scenario_definitions.h"
#include "ai/squads.h"
#include "ai/styles.h"
#include "ai/zone.h"
#include "cseries/cseries_errors.h"
#include "cseries/runtime_platform.h"
#include "cseries/sort.h"
#include "cutscene/recorded_animation_definitions.h"
#include "hs/hs.h"
#include "hs/hs_scenario_definitions.h"
#include "main/console.h"
#include "math/real_math.h"
#include "scenario/scenario.h"
#include "scenario/scenario_definitions.h"
#include "scenario/scenario_object_definitions.h"
#include "scenario/scenario_resource_definitions.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/files.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"
#include "toolbox/tag_helpers.h"

#include <malloc.h>
#include <stddef.h>
#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\scenario\\scenario_resource_definitions.cpp"

#define HS_SOURCE_FILE_TAG 'hsc*'
#define SCENARIO_AI_RESOURCE_TAG 'ai**'

/* The fields of a resource are sorted by their type. */
enum scenario_resource_field_type
{
	_scenario_resource_field_replace_block = 0,
	_scenario_resource_field_replace_data,
	_scenario_resource_field_append_block,
	_scenario_resource_field_master_block,        /* stays in the scenario, the resource only has a copy */
	_scenario_resource_field_terminator,
	NUMBER_OF_SCENARIO_RESOURCE_FIELD_TYPES
};

enum split_ai_action
{
	_split_ai_action_load = 0,
	_split_ai_action_save,
	_split_ai_action_adjust_indexes,
	_split_ai_action_append,
	NUMBER_OF_SPLIT_AI_ACTIONS
};

/* ---------- types */

struct scenario_resource_field_definition
{
	scenario_resource_field_type type;
	void const *definition;                       /* tag_block_definition or tag_data_definition */
	long scenario_offset;
	long resource_offset;
	long order;
};

struct scenario_resource_private_definition
{
	scenario_resource_type type;
	unsigned long group_tag;
	scenario_resource_field_definition fields[];
};

/* scenery, bipeds, vehicles, equipment, weapons, sound scenery and lights */
struct scenario_objects_resource
{
	tag_block object_names;
	tag_block environment_objects;
	tag_block structure_bsp_references;
	tag_block palette;
	tag_block objects;
};

struct scenario_devices_resource
{
	tag_block object_names;
	tag_block environment_objects;
	tag_block structure_bsp_references;
	tag_block device_groups;
	tag_block machines;
	tag_block machine_palette;
	tag_block controls;
	tag_block control_palette;
	tag_block light_fixtures;
	tag_block light_fixture_palette;
};

struct scenario_decals_resource
{
	tag_block palette;
	tag_block decals;
};

struct scenario_cinematics_resource
{
	tag_block flags;
	tag_block camera_points;
	tag_block recorded_animations;
};

struct scenario_trigger_volumes_resource
{
	tag_block trigger_volumes;
};

struct scenario_cluster_data_resource
{
	tag_block cluster_data;
	tag_block background_sound_palette;
	tag_block sound_environment_palette;
};

struct scenario_ai_resource
{
	tag_block style_palette;
	tag_block squad_groups;
	tag_block squads;
	tag_block zones;
	tag_block character_palette;
	tag_block animation_references;
	tag_block script_references;
	tag_block recording_references;
	tag_block conversations;
	tag_block scripting_data;
	tag_block orders;
	tag_block triggers;
};

/* ---------- prototypes */

static bool sort_resource_field(scenario_resource_field_definition const *field0, scenario_resource_field_definition const *field1, void const *data);

static scenario_resource_private_definition const *get_resource_definition(long type);
static int __cdecl alphabetize_file_references(void const *element0, void const *element1);
static bool create_hs_source_file(file_reference *file, char const *name, tag_reference *reference);
static long scenario_resource_type_from_block_definition(tag_block_definition const *definition);
static long get_loadable_tag_index(long tag_index);
static long find_or_create_resource_tag(unsigned long group_tag, char const *name);
static bool scenario_resource_type_can_edit(long scenario_index, long type);
static bool block_definition_has_block_definition_recursive(tag_block_definition const *block_definition, tag_block_definition const *definition);
static bool tag_block_match_element_recursive(tag_field const *fields, void *element0, void *element1);
static long tag_block_find_element(tag_block *block, tag_block *source_block, long source_index);
static bool block_is_ai_struct_block(tag_block_definition const *definition);
static bool scenario_update_split_ai_recursive(long scenario_index, long ai_resource_index, tag_block *scenario_block, tag_block *resource_block, split_ai_action action);
static bool scenario_update_split_ai(long scenario_index, long ai_resource_index, split_ai_action action);
static bool scenario_handle_split_ai_action(long scenario_index, long ai_resource_index, tag_block *scenario_block, tag_block *ai_resource_block, split_ai_action action);

/* ---------- globals */

extern tag_block_definition cs_script_data_block;
extern tag_block_definition structure_bsp_background_sound_palette_block;
extern tag_block_definition structure_bsp_sound_environment_palette_block;

long default_scenario_ai_type = _scenario_ai_resource0;

/* the first field of each resource that is not merged into the scenario */
scenario_resource_field_definition const *master_block_start[NUMBER_OF_SCENARIO_RESOURCE_TYPES];

static char const *scenario_resource_names[] =
{
	"scenery",
	"bipeds",
	"vehicles",
	"equipment",
	"weapons",
	"sound_scenery",
	"lights",
	"devices",
	"decals",
	"cinematics",
	"trigger_volumes",
	"cluster data"
};

static char const *scenario_ai_resource_names[] =
{
	"master",
	"cinematic"
};

scenario_resource_private_definition scenery_resource_private_definition =
{
	_scenario_resource_scenery,
	'*cen',
	{
		{ _scenario_resource_field_append_block, &scenario_object_names_block, offsetof(scenario, object_names), offsetof(scenario_objects_resource, object_names) },
		{ _scenario_resource_field_append_block, &scenario_environment_object_block, offsetof(scenario, environment_objects), offsetof(scenario_objects_resource, environment_objects) },
		{ _scenario_resource_field_master_block, &scenario_structure_bsp_reference_block, offsetof(scenario, structure_bsp_references), offsetof(scenario_objects_resource, structure_bsp_references) },
		{ _scenario_resource_field_replace_block, &scenario_scenery_block, offsetof(scenario, scenery), offsetof(scenario_objects_resource, objects) },
		{ _scenario_resource_field_replace_block, &scenario_scenery_palette_block, offsetof(scenario, scenery_palette), offsetof(scenario_objects_resource, palette) },
		{ _scenario_resource_field_terminator }
	}
};

TAG_GROUP(scenario_scenery_resource, '*cen', 1, sizeof(scenario_objects_resource), FLAG(_tag_group_can_be_reloaded_bit) | FLAG(_tag_group_is_part_of_scenario_bit), NONE, NULL)
{
	{ _field_block, "names", &scenario_object_names_block },
	{ _field_block, "environment objects", &scenario_environment_object_block },
	{ _field_block, "structure references", &scenario_structure_bsp_reference_block },
	{ _field_block, "palette", &scenario_scenery_palette_block },
	{ _field_block, "objects", &scenario_scenery_block },
	FIELD_TERMINATOR
};

scenario_resource_private_definition biped_resource_private_definition =
{
	_scenario_resource_bipeds,
	'*ipd',
	{
		{ _scenario_resource_field_append_block, &scenario_object_names_block, offsetof(scenario, object_names), offsetof(scenario_objects_resource, object_names) },
		{ _scenario_resource_field_append_block, &scenario_environment_object_block, offsetof(scenario, environment_objects), offsetof(scenario_objects_resource, environment_objects) },
		{ _scenario_resource_field_master_block, &scenario_structure_bsp_reference_block, offsetof(scenario, structure_bsp_references), offsetof(scenario_objects_resource, structure_bsp_references) },
		{ _scenario_resource_field_replace_block, &scenario_biped_block, offsetof(scenario, bipeds), offsetof(scenario_objects_resource, objects) },
		{ _scenario_resource_field_replace_block, &scenario_biped_palette_block, offsetof(scenario, biped_palette), offsetof(scenario_objects_resource, palette) },
		{ _scenario_resource_field_terminator }
	}
};

TAG_GROUP(scenario_bipeds_resource, '*ipd', 1, sizeof(scenario_objects_resource), FLAG(_tag_group_can_be_reloaded_bit) | FLAG(_tag_group_is_part_of_scenario_bit), NONE, NULL)
{
	{ _field_block, "names", &scenario_object_names_block },
	{ _field_block, "environment objects", &scenario_environment_object_block },
	{ _field_block, "structure references", &scenario_structure_bsp_reference_block },
	{ _field_block, "palette", &scenario_biped_palette_block },
	{ _field_block, "objects", &scenario_biped_block },
	FIELD_TERMINATOR
};

scenario_resource_private_definition vehicle_resource_private_definition =
{
	_scenario_resource_vehicles,
	'*ehi',
	{
		{ _scenario_resource_field_append_block, &scenario_object_names_block, offsetof(scenario, object_names), offsetof(scenario_objects_resource, object_names) },
		{ _scenario_resource_field_append_block, &scenario_environment_object_block, offsetof(scenario, environment_objects), offsetof(scenario_objects_resource, environment_objects) },
		{ _scenario_resource_field_master_block, &scenario_structure_bsp_reference_block, offsetof(scenario, structure_bsp_references), offsetof(scenario_objects_resource, structure_bsp_references) },
		{ _scenario_resource_field_replace_block, &scenario_vehicle_block, offsetof(scenario, vehicles), offsetof(scenario_objects_resource, objects) },
		{ _scenario_resource_field_replace_block, &scenario_vehicle_palette_block, offsetof(scenario, vehicle_palette), offsetof(scenario_objects_resource, palette) },
		{ _scenario_resource_field_terminator }
	}
};

TAG_GROUP(scenario_vehicles_resource, '*ehi', 1, sizeof(scenario_objects_resource), FLAG(_tag_group_can_be_reloaded_bit) | FLAG(_tag_group_is_part_of_scenario_bit), NONE, NULL)
{
	{ _field_block, "names", &scenario_object_names_block },
	{ _field_block, "environment objects", &scenario_environment_object_block },
	{ _field_block, "structure references", &scenario_structure_bsp_reference_block },
	{ _field_block, "palette", &scenario_vehicle_palette_block },
	{ _field_block, "objects", &scenario_vehicle_block },
	FIELD_TERMINATOR
};

scenario_resource_private_definition equipment_resource_private_definition =
{
	_scenario_resource_equipment,
	'*qip',
	{
		{ _scenario_resource_field_append_block, &scenario_object_names_block, offsetof(scenario, object_names), offsetof(scenario_objects_resource, object_names) },
		{ _scenario_resource_field_append_block, &scenario_environment_object_block, offsetof(scenario, environment_objects), offsetof(scenario_objects_resource, environment_objects) },
		{ _scenario_resource_field_master_block, &scenario_structure_bsp_reference_block, offsetof(scenario, structure_bsp_references), offsetof(scenario_objects_resource, structure_bsp_references) },
		{ _scenario_resource_field_replace_block, &scenario_equipment_block, offsetof(scenario, equipment), offsetof(scenario_objects_resource, objects) },
		{ _scenario_resource_field_replace_block, &scenario_equipment_palette_block, offsetof(scenario, equipment_palette), offsetof(scenario_objects_resource, palette) },
		{ _scenario_resource_field_terminator }
	}
};

TAG_GROUP(scenario_equipment_resource, '*qip', 1, sizeof(scenario_objects_resource), FLAG(_tag_group_can_be_reloaded_bit) | FLAG(_tag_group_is_part_of_scenario_bit), NONE, NULL)
{
	{ _field_block, "names", &scenario_object_names_block },
	{ _field_block, "environment objects", &scenario_environment_object_block },
	{ _field_block, "structure references", &scenario_structure_bsp_reference_block },
	{ _field_block, "palette", &scenario_equipment_palette_block },
	{ _field_block, "objects", &scenario_equipment_block },
	FIELD_TERMINATOR
};

scenario_resource_private_definition weapon_resource_private_definition =
{
	_scenario_resource_weapons,
	'*eap',
	{
		{ _scenario_resource_field_append_block, &scenario_object_names_block, offsetof(scenario, object_names), offsetof(scenario_objects_resource, object_names) },
		{ _scenario_resource_field_append_block, &scenario_environment_object_block, offsetof(scenario, environment_objects), offsetof(scenario_objects_resource, environment_objects) },
		{ _scenario_resource_field_master_block, &scenario_structure_bsp_reference_block, offsetof(scenario, structure_bsp_references), offsetof(scenario_objects_resource, structure_bsp_references) },
		{ _scenario_resource_field_replace_block, &scenario_weapon_block, offsetof(scenario, weapons), offsetof(scenario_objects_resource, objects) },
		{ _scenario_resource_field_replace_block, &scenario_weapon_palette_block, offsetof(scenario, weapon_palette), offsetof(scenario_objects_resource, palette) },
		{ _scenario_resource_field_terminator }
	}
};

TAG_GROUP(scenario_weapons_resource, '*eap', 1, sizeof(scenario_objects_resource), FLAG(_tag_group_can_be_reloaded_bit) | FLAG(_tag_group_is_part_of_scenario_bit), NONE, NULL)
{
	{ _field_block, "names", &scenario_object_names_block },
	{ _field_block, "environment objects", &scenario_environment_object_block },
	{ _field_block, "structure references", &scenario_structure_bsp_reference_block },
	{ _field_block, "palette", &scenario_weapon_palette_block },
	{ _field_block, "objects", &scenario_weapon_block },
	FIELD_TERMINATOR
};

scenario_resource_private_definition sound_scenery_resource_private_definition =
{
	_scenario_resource_sound_scenery,
	'*sce',
	{
		{ _scenario_resource_field_append_block, &scenario_object_names_block, offsetof(scenario, object_names), offsetof(scenario_objects_resource, object_names) },
		{ _scenario_resource_field_append_block, &scenario_environment_object_block, offsetof(scenario, environment_objects), offsetof(scenario_objects_resource, environment_objects) },
		{ _scenario_resource_field_master_block, &scenario_structure_bsp_reference_block, offsetof(scenario, structure_bsp_references), offsetof(scenario_objects_resource, structure_bsp_references) },
		{ _scenario_resource_field_replace_block, &scenario_sound_scenery_block, offsetof(scenario, sound_scenery), offsetof(scenario_objects_resource, objects) },
		{ _scenario_resource_field_replace_block, &scenario_sound_scenery_palette_block, offsetof(scenario, sound_scenery_palette), offsetof(scenario_objects_resource, palette) },
		{ _scenario_resource_field_terminator }
	}
};

TAG_GROUP(scenario_sound_scenery_resource, '*sce', 1, sizeof(scenario_objects_resource), FLAG(_tag_group_can_be_reloaded_bit) | FLAG(_tag_group_is_part_of_scenario_bit), NONE, NULL)
{
	{ _field_block, "names", &scenario_object_names_block },
	{ _field_block, "environment objects", &scenario_environment_object_block },
	{ _field_block, "structure references", &scenario_structure_bsp_reference_block },
	{ _field_block, "palette", &scenario_sound_scenery_palette_block },
	{ _field_block, "objects", &scenario_sound_scenery_block },
	FIELD_TERMINATOR
};

scenario_resource_private_definition lights_resource_private_definition =
{
	_scenario_resource_lights,
	'*igh',
	{
		{ _scenario_resource_field_append_block, &scenario_object_names_block, offsetof(scenario, object_names), offsetof(scenario_objects_resource, object_names) },
		{ _scenario_resource_field_append_block, &scenario_environment_object_block, offsetof(scenario, environment_objects), offsetof(scenario_objects_resource, environment_objects) },
		{ _scenario_resource_field_master_block, &scenario_structure_bsp_reference_block, offsetof(scenario, structure_bsp_references), offsetof(scenario_objects_resource, structure_bsp_references) },
		{ _scenario_resource_field_replace_block, &scenario_light_block, offsetof(scenario, lights), offsetof(scenario_objects_resource, objects) },
		{ _scenario_resource_field_replace_block, &scenario_light_palette_block, offsetof(scenario, lights_palette), offsetof(scenario_objects_resource, palette) },
		{ _scenario_resource_field_terminator }
	}
};

TAG_GROUP(scenario_lights_resource, '*igh', 1, sizeof(scenario_objects_resource), FLAG(_tag_group_can_be_reloaded_bit) | FLAG(_tag_group_is_part_of_scenario_bit), NONE, NULL)
{
	{ _field_block, "names", &scenario_object_names_block },
	{ _field_block, "environment objects", &scenario_environment_object_block },
	{ _field_block, "structure references", &scenario_structure_bsp_reference_block },
	{ _field_block, "palette", &scenario_light_palette_block },
	{ _field_block, "objects", &scenario_light_block },
	FIELD_TERMINATOR
};

scenario_resource_private_definition devices_resource_private_definition =
{
	_scenario_resource_devices,
	'dgr*',
	{
		{ _scenario_resource_field_append_block, &scenario_object_names_block, offsetof(scenario, object_names), offsetof(scenario_devices_resource, object_names) },
		{ _scenario_resource_field_append_block, &scenario_environment_object_block, offsetof(scenario, environment_objects), offsetof(scenario_devices_resource, environment_objects) },
		{ _scenario_resource_field_master_block, &scenario_structure_bsp_reference_block, offsetof(scenario, structure_bsp_references), offsetof(scenario_devices_resource, structure_bsp_references) },
		{ _scenario_resource_field_replace_block, &scenario_machine_block, offsetof(scenario, machines), offsetof(scenario_devices_resource, machines) },
		{ _scenario_resource_field_replace_block, &scenario_machine_palette_block, offsetof(scenario, machine_palette), offsetof(scenario_devices_resource, machine_palette) },
		{ _scenario_resource_field_replace_block, &scenario_control_block, offsetof(scenario, controls), offsetof(scenario_devices_resource, controls) },
		{ _scenario_resource_field_replace_block, &scenario_control_palette_block, offsetof(scenario, control_palette), offsetof(scenario_devices_resource, control_palette) },
		{ _scenario_resource_field_replace_block, &scenario_light_fixture_block, offsetof(scenario, light_fixtures), offsetof(scenario_devices_resource, light_fixtures) },
		{ _scenario_resource_field_replace_block, &scenario_light_fixture_palette_block, offsetof(scenario, light_fixture_palette), offsetof(scenario_devices_resource, light_fixture_palette) },
		{ _scenario_resource_field_terminator }
	}
};

TAG_GROUP(scenario_devices_resource, 'dgr*', 1, sizeof(scenario_devices_resource), FLAG(_tag_group_can_be_reloaded_bit) | FLAG(_tag_group_is_part_of_scenario_bit), NONE, NULL)
{
	{ _field_block, "names", &scenario_object_names_block },
	{ _field_block, "environment objects", &scenario_environment_object_block },
	{ _field_block, "structure references", &scenario_structure_bsp_reference_block },
	{ _field_block, "device groups", &device_group_block },
	{ _field_block, "machines", &scenario_machine_block },
	{ _field_block, "machine palette", &scenario_machine_palette_block },
	{ _field_block, "controls", &scenario_control_block },
	{ _field_block, "control palette", &scenario_control_palette_block },
	{ _field_block, "light fixtures", &scenario_light_fixture_block },
	{ _field_block, "light fixture palette", &scenario_light_fixture_palette_block },
	FIELD_TERMINATOR
};

scenario_resource_private_definition decal_resource_private_definition =
{
	_scenario_resource_decals,
	'dec*',
	{
		{ _scenario_resource_field_replace_block, &scenario_decal_palette_block, offsetof(scenario, decal_palette), offsetof(scenario_decals_resource, palette) },
		{ _scenario_resource_field_replace_block, &scenario_decals_block, offsetof(scenario, decals), offsetof(scenario_decals_resource, decals) },
		{ _scenario_resource_field_terminator }
	}
};

TAG_GROUP(scenario_decals_resource, 'dec*', 1, sizeof(scenario_decals_resource), FLAG(_tag_group_can_be_reloaded_bit) | FLAG(_tag_group_is_part_of_scenario_bit), NONE, NULL)
{
	{ _field_block, "palette", &scenario_decal_palette_block },
	{ _field_block, "decals", &scenario_decals_block },
	FIELD_TERMINATOR
};

scenario_resource_private_definition cinematic_resource_private_definition =
{
	_scenario_resource_cinematics,
	'cin*',
	{
		{ _scenario_resource_field_replace_block, &scenario_cutscene_flag_block, offsetof(scenario, cutscene_flags), offsetof(scenario_cinematics_resource, flags) },
		{ _scenario_resource_field_replace_block, &scenario_cutscene_camera_point_block, offsetof(scenario, cutscene_camera_points), offsetof(scenario_cinematics_resource, camera_points) },
		{ _scenario_resource_field_replace_block, &recorded_animation_block, offsetof(scenario, recorded_animations), offsetof(scenario_cinematics_resource, recorded_animations) },
		{ _scenario_resource_field_terminator }
	}
};

TAG_GROUP(scenario_cinematics_resource, 'cin*', 1, sizeof(scenario_cinematics_resource), FLAG(_tag_group_can_be_reloaded_bit) | FLAG(_tag_group_is_part_of_scenario_bit), NONE, NULL)
{
	{ _field_block, "flags", &scenario_cutscene_flag_block },
	{ _field_block, "camera points", &scenario_cutscene_camera_point_block },
	{ _field_block, "recorded animations", &recorded_animation_block },
	FIELD_TERMINATOR
};

scenario_resource_private_definition trigger_volume_resource_private_definition =
{
	_scenario_resource_trigger_volumes,
	'trg*',
	{
		{ _scenario_resource_field_replace_block, &scenario_trigger_volume_block, offsetof(scenario, trigger_volumes), offsetof(scenario_trigger_volumes_resource, trigger_volumes) },
		{ _scenario_resource_field_terminator }
	}
};

TAG_GROUP(scenario_trigger_volumes_resource, 'trg*', 1, sizeof(scenario_trigger_volumes_resource), FLAG(_tag_group_can_be_reloaded_bit) | FLAG(_tag_group_is_part_of_scenario_bit), NONE, NULL)
{
	{ _field_block, "trigger volumes", &scenario_trigger_volume_block },
	FIELD_TERMINATOR
};

scenario_resource_private_definition cluster_data_resource_private_definition =
{
	_scenario_resource_cluster_data,
	'clu*',
	{
		{ _scenario_resource_field_replace_block, &scenario_cluster_data_block, offsetof(scenario, cluster_data), offsetof(scenario_cluster_data_resource, cluster_data) },
		{ _scenario_resource_field_replace_block, &structure_bsp_background_sound_palette_block, offsetof(scenario, background_sound_palette), offsetof(scenario_cluster_data_resource, background_sound_palette) },
		{ _scenario_resource_field_replace_block, &structure_bsp_sound_environment_palette_block, offsetof(scenario, sound_environment_palette), offsetof(scenario_cluster_data_resource, sound_environment_palette) },
		{ _scenario_resource_field_terminator }
	}
};

TAG_GROUP(scenario_cluster_data_resource, 'clu*', 1, sizeof(scenario_cluster_data_resource), FLAG(_tag_group_can_be_reloaded_bit) | FLAG(_tag_group_is_part_of_scenario_bit), NONE, NULL)
{
	{ _field_block, "cluster data", &scenario_cluster_data_block },
	{ _field_block, "background sound palette", &structure_bsp_background_sound_palette_block },
	{ _field_block, "sound environment palette", &structure_bsp_sound_environment_palette_block },
	FIELD_TERMINATOR
};

TAG_GROUP_WITH_BLOCK(scenario_hs_source_file, HS_SOURCE_FILE_TAG, 1, FLAG(_tag_group_can_be_reloaded_bit) | FLAG(_tag_group_is_part_of_scenario_bit), NONE, NULL, hs_source_files_block);

TAG_GROUP(scenario_ai_resource, SCENARIO_AI_RESOURCE_TAG, 1, sizeof(scenario_ai_resource), FLAG(_tag_group_can_be_reloaded_bit) | FLAG(_tag_group_is_part_of_scenario_bit), NONE, NULL)
{
	{ _field_block, "style pallette", &style_palette_block },
	{ _field_block, "squad groups", &squad_groups_block },
	{ _field_block, "squads", &squads_block },
	{ _field_block, "zones", &zone_block },
	{ _field_block, "character palette", &character_palette_block },
	{ _field_block, "ai animation references", &ai_animation_reference_block },
	{ _field_block, "ai script references", &ai_script_reference_block },
	{ _field_block, "ai recording references", &ai_recording_reference_block },
	{ _field_block, "ai conversations", &ai_conversation_block },
	{ _field_block, "scripting data", &cs_script_data_block },
	{ _field_block, "Orders", &orders_block },
	{ _field_block, "Triggers", &triggers_block },
	FIELD_TERMINATOR
};

/* blocks of one element, whose own blocks are appended */
static tag_block_definition const *split_ai_recursive_blocks[] =
{
	&cs_script_data_block
};

static TAG_REFERENCE_DEFINITION(scenario_resource_reference, NONE);

static TAG_REFERENCE_DEFINITION(scenario_hs_source_reference, HS_SOURCE_FILE_TAG);

tag_reference_definition scenario_ai_resource_reference_definition = { FLAG(_tag_reference_non_resolving_bit), SCENARIO_AI_RESOURCE_TAG, NULL };

TAG_BLOCK(scenario_resource_reference_block, NUMBER_OF_SCENARIO_RESOURCE_TYPES, sizeof(tag_reference), NULL, NULL, NULL)
{
	{ _field_tag_reference, "reference*", &scenario_resource_reference },
	FIELD_TERMINATOR
};

TAG_BLOCK(scenario_hs_source_reference_block, k_maximum_hs_source_files_per_scenario, sizeof(tag_reference), NULL, NULL, NULL)
{
	{ _field_tag_reference, "reference*", &scenario_hs_source_reference },
	FIELD_TERMINATOR
};

TAG_BLOCK(scenario_ai_resource_reference_block, k_number_of_scenario_ai_types, sizeof(tag_reference), NULL, NULL, NULL)
{
	{ _field_tag_reference, "reference*", &scenario_ai_resource_reference_definition },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(scenario_resources_block, 1, sizeof(scenario_resources_definition), NULL, NULL, NULL)
{
	{ _field_block, "references*", &scenario_resource_reference_block },
	{ _field_block, "script source*", &scenario_hs_source_reference_block },
	{ _field_block, "ai resources*", &scenario_ai_resource_reference_block },
	FIELD_TERMINATOR
};

/* in the order of scenario_resource_type */
static scenario_resource_private_definition *scenario_resource_private_definitions[] =
{
	&scenery_resource_private_definition,
	&biped_resource_private_definition,
	&vehicle_resource_private_definition,
	&equipment_resource_private_definition,
	&weapon_resource_private_definition,
	&sound_scenery_resource_private_definition,
	&lights_resource_private_definition,
	&devices_resource_private_definition,
	&decal_resource_private_definition,
	&cinematic_resource_private_definition,
	&trigger_volume_resource_private_definition,
	&cluster_data_resource_private_definition
};

/* ---------- code */

static scenario_resource_private_definition const *get_resource_definition(long type)
{
	return IN_RANGE(type, 0, NUMBER_OF_SCENARIO_RESOURCE_TYPES - 1) ? scenario_resource_private_definitions[type] : NULL;
}

static bool sort_resource_field(scenario_resource_field_definition const *field0, scenario_resource_field_definition const *field1, void const *data)
{
	return field0->type == field1->type ? field0->order > field1->order : field0->type > field1->type;
}

static long scenario_resource_type_from_block_definition(tag_block_definition const *definition)
{
	bool found = false;
	long type;

	for (type = 0; type < NUMBER_OF_SCENARIO_RESOURCE_TYPES; type++)
	{
		scenario_resource_field_definition const *resource_field;

		for (resource_field = get_resource_definition(type)->fields; resource_field->type != _scenario_resource_field_terminator; resource_field++)
		{
			if (resource_field->type == _scenario_resource_field_replace_block && resource_field->definition == definition)
			{
				found = true;
				break;
			}
		}

		if (found)
		{
			break;
		}
	}

	return type == NUMBER_OF_SCENARIO_RESOURCE_TYPES ? NONE : type;
}

static long get_loadable_tag_index(long tag_index)
{
	long loadable_tag_index = tag_index;

	if (get_runtime_platform_type() != _runtime_platform_xbox)
	{
		loadable_tag_index = tag_copy(tag_index);
	}

	match_assert(THIS_FILE, 1150, loadable_tag_index!=NONE);

	return loadable_tag_index;
}

static long find_or_create_resource_tag(unsigned long group_tag, char const *name)
{
	long tag_index = tag_loaded_exact(group_tag, name);

	if (tag_index == NONE)
	{
		tag_index = tag_new(group_tag, name);

		match_assert(THIS_FILE, 1167, tag_index!=NONE);
	}

	return tag_index;
}

static bool scenario_resource_type_can_edit(long scenario_index, long type)
{
	bool can_edit = true;
	scenario *scenario = scenario_get(scenario_index);

	if (scenario->scenario_resources.count)
	{
		scenario_resources_definition *resources = TAG_BLOCK_GET_ELEMENT(&scenario->scenario_resources, 0, scenario_resources_definition);

		if (IN_RANGE(type, 0, resources->references.count - 1))
		{
			tag_reference *reference = TAG_BLOCK_GET_ELEMENT(&resources->references, type, tag_reference);

			can_edit = !tag_file_read_only(reference->group_tag, reference->name);
		}
	}

	return can_edit;
}

static bool block_definition_has_block_definition_recursive(tag_block_definition const *block_definition, tag_block_definition const *definition)
{
	bool found = false;
	c_tag_field_scanner block_scanner(block_definition->current_field_set->field_ptr, NULL);

	block_scanner.add_scan_type(_field_block);

	while (block_scanner.next())
	{
		tag_block_definition const *child_definition = (tag_block_definition const *)block_scanner.definition();

		if (child_definition == definition || block_definition_has_block_definition_recursive(child_definition, definition))
		{
			found = true;
			break;
		}
	}

	return found;
}

bool tag_is_scenario_resource(long tag_index)
{
	unsigned long group_tag = tag_get_group_tag(tag_index);
	bool found = false;
	unsigned long type;

	for (type = 0; type < NUMBEROF(scenario_resource_private_definitions); type++)
	{
		if (scenario_resource_private_definitions[type]->group_tag == group_tag)
		{
			found = true;
			break;
		}
	}

	return found;
}

bool scenario_resource_can_edit_block_definition(long scenario_index, tag_block_definition const *definition, bool *block_in_resource)
{
	long type = scenario_resource_type_from_block_definition(definition);
	bool can_edit = true;

	match_assert(THIS_FILE, 1244, block_in_resource);

	*block_in_resource = false;

	if (type != NONE)
	{
		*block_in_resource = true;
		can_edit = scenario_resource_type_can_edit(scenario_index, type);
	}
	else if (scenario_has_split_ai_resources(scenario_index))
	{
		tag_group *group = tag_group_get(SCENARIO_AI_RESOURCE_TAG);

		if (block_definition_has_block_definition_recursive(group->header_block_definition, definition))
		{
			can_edit = scenario_active_ai_resource_editable(scenario_index);
			*block_in_resource = true;
		}
	}

	return can_edit;
}

void scenario_resources_initialize(void)
{
	long type;

	for (type = 0; type < NUMBER_OF_SCENARIO_RESOURCE_TYPES; type++)
	{
		scenario_resource_private_definition *definition = (scenario_resource_private_definition *)get_resource_definition(type);
		scenario_resource_field_definition *fields = definition->fields;
		long field_index;

		for (field_index = 0; fields[field_index].type != _scenario_resource_field_terminator; field_index++)
		{
		}

		qsort_elements(fields, field_index, sizeof(scenario_resource_field_definition), (sort_elements_compare_function)sort_resource_field, NULL);

		for (field_index = 0; fields[field_index].type < _scenario_resource_field_master_block; field_index++)
		{
		}

		master_block_start[type] = &definition->fields[field_index];
	}
}

void scenario_resource_save_begin(scenario_resources_definition *resources)
{
	long type;

	tag_block_resize(&resources->references, NUMBER_OF_SCENARIO_RESOURCE_TYPES);

	for (type = 0; type < NUMBER_OF_SCENARIO_RESOURCE_TYPES; type++)
	{
		tag_reference *reference = TAG_BLOCK_GET_ELEMENT(&resources->references, type, tag_reference);

		reference->index = NONE;
	}
}

bool scenario_resource_save(long scenario_index, char const *name, scenario_resources_definition *resources, scenario_resource_type type, bool check_read_only)
{
	bool success = false;
	scenario_resource_private_definition const *definition;
	tag_reference *reference;
	char temp_resource_path[TAG_FILE_NAME_LENGTH + 1];

	match_assert(THIS_FILE, 1453, IN_RANGE(type, 0, NUMBER_OF_SCENARIO_RESOURCE_TYPES-1));

	definition = get_resource_definition(type);
	reference = TAG_BLOCK_GET_ELEMENT(&resources->references, type, tag_reference);

	if (!name)
	{
		name = temp_resource_path;
		csstrnzcpy(temp_resource_path, reference->name, sizeof(temp_resource_path));
	}

	if (check_read_only && tag_file_read_only(reference->group_tag, name))
	{
		error(_error_silent, "could not save changes made to '%s.%s'", name, tag_group_get(definition->group_tag)->name);
	}
	else
	{
		long resource_index = find_or_create_resource_tag(definition->group_tag, name);
		scenario *scenario = scenario_get(scenario_index);
		void *resource = tag_get(definition->group_tag, resource_index);
		scenario_resource_field_definition const *fields = definition->fields;
		long previous_resource_type_check = 0;
		long field_index;

		for (field_index = 0; fields[field_index].type != _scenario_resource_field_terminator; field_index++)
		{
			scenario_resource_field_definition const *resource_field = &fields[field_index];
			void *source;
			void *dest;

			match_assert(THIS_FILE, 1480, resource_field->type>=previous_resource_type_check);
			previous_resource_type_check = resource_field->type;

			source = (byte *)scenario + resource_field->scenario_offset;
			dest = (byte *)resource + resource_field->resource_offset;

			switch (resource_field->type)
			{
				case _scenario_resource_field_replace_block:
				{
					tag_block *source_block = (tag_block *)source;
					tag_block *dest_block = (tag_block *)dest;

					match_assert(THIS_FILE, 1492, source_block->definition==resource_field->definition);
					match_assert(THIS_FILE, 1495, dest_block->definition==resource_field->definition);

					tag_block_delete_all_elements(dest_block);
					duplicate_recursive_tag_block_elements(source_block, dest_block);
					break;
				}
				case _scenario_resource_field_replace_data:
				{
					tag_data *source_data = (tag_data *)source;
					tag_data *dest_data = (tag_data *)dest;
					tag_field field;

					match_assert(THIS_FILE, 1506, source_data->definition==resource_field->definition);
					match_assert(THIS_FILE, 1509, dest_data->definition==resource_field->definition);

					field.name = "";
					field.type = _field_data;
					field.definition = source_data->definition;
					tag_field_copy(&field, dest_data, source_data);
					break;
				}
				case _scenario_resource_field_append_block:
				case _scenario_resource_field_master_block:
				{
					tag_block *source_block = (tag_block *)source;
					tag_block *dest_block = (tag_block *)dest;

					match_assert(THIS_FILE, 1525, source_block->definition==resource_field->definition);
					match_assert(THIS_FILE, 1528, dest_block->definition==resource_field->definition);

					tag_block_delete_all_elements(dest_block);

					/* only copy the elements that the resource uses */
					{
						array_template<long> element_bit_vector;
						long element_index;

						element_bit_vector.resize(BIT_VECTOR_SIZE_IN_LONGS(source_block->count));
						element_bit_vector.bit_vector_clear();

						{
							recursive_field_iterator field_iter(resource_index);

							field_iter.add_scan_type(_field_short_block_index);
							field_iter.add_scan_type(_field_short_block_index_custom_search);
							field_iter.add_scan_type(_field_long_block_index);
							field_iter.add_scan_type(_field_long_block_index_custom_search);

							while (field_iter.next())
							{
								tag_field const *field = field_iter.get().field;
								void const *parent_element = field_iter.get().base_address;
								void *address = field_iter.get().address;

								if (tag_block_index_resolve(resource_index, field, address, parent_element) == dest_block)
								{
									long block_index = tag_field_get_block_index(field, address, false);

									if (IN_RANGE(block_index, 0, source_block->count - 1))
									{
										element_bit_vector.bit_vector_set_flag(block_index, true);
									}
									else
									{
										tag_field_set_block_index(field, address, NONE, false);
									}
								}
							}
						}

						array_template<long> old_to_new_block_index_map;

						old_to_new_block_index_map.resize(source_block->count);
						old_to_new_block_index_map.fill(NONE);

						for (element_index = 0; element_index < source_block->count; element_index++)
						{
							if (element_bit_vector.bit_vector_test_flag(element_index))
							{
								long new_index = tag_block_add_element(dest_block);

								if (new_index != NONE)
								{
									duplicate_recursive_tag_block(source_block, element_index, dest_block, new_index);
									old_to_new_block_index_map.element(element_index) = new_index;
								}
							}
						}

						match_assert(THIS_FILE, 1590, old_to_new_block_index_map.count==source_block->count);

						tag_block_indexes_adjust(resource_index, dest_block, old_to_new_block_index_map.get_elements(), source_block->count);
					}
					break;
				}
				default:
				{
					match_vwarn(THIS_FILE, 1599, false, NULL);
					break;
				}
			}
		}

		reference->index = resource_index;
		success = true;
	}

	return success;
}

bool scenario_resource_save_end(scenario_resources_definition *resources, bool cancelled, bool save)
{
	long type;

	for (type = 0; type < NUMBER_OF_SCENARIO_RESOURCE_TYPES; type++)
	{
		tag_reference *reference = TAG_BLOCK_GET_ELEMENT(&resources->references, type, tag_reference);

		if (reference->index != NONE)
		{
			if (save)
			{
				tag_save(reference->index);
			}

			tag_reference_set(reference, tag_get_group_tag(reference->index), tag_get_name(reference->index));
		}
	}

	return false;
}

bool scenario_resource_load(long scenario_index, scenario_resources_definition const *resources, scenario_resource_type type)
{
	bool success;

	match_assert(THIS_FILE, 1633, IN_RANGE(type, 0, NUMBER_OF_SCENARIO_RESOURCE_TYPES-1));

	success = false;

	if (IN_RANGE(type, 0, resources->references.count - 1))
	{
		scenario_resource_private_definition const *definition = get_resource_definition(type);
		tag_reference *resource_reference = TAG_BLOCK_GET_ELEMENT(&resources->references, type, tag_reference);

		if (resource_reference->index != NONE)
		{
			long resource_index = get_loadable_tag_index(resource_reference->index);
			scenario *scenario = scenario_get(scenario_index);
			void *resource = tag_get(definition->group_tag, resource_index);
			scenario_resource_field_definition const *fields = definition->fields;
			long previous_resource_type_check;
			long field_index;

			/* the indexes have to be right before the blocks with references to them are copied */
			previous_resource_type_check = 0;

			for (field_index = 0; fields[field_index].type != _scenario_resource_field_terminator; field_index++)
			{
				scenario_resource_field_definition const *resource_field = &fields[field_index];
				tag_block *dest_block;

				match_assert(THIS_FILE, 1663, resource_field->type>=previous_resource_type_check);
				previous_resource_type_check = resource_field->type;

				dest_block = (tag_block *)((byte *)scenario + resource_field->scenario_offset);

				switch (resource_field->type)
				{
					case _scenario_resource_field_append_block:
					case _scenario_resource_field_master_block:
					{
						tag_block *source_block = (tag_block *)((byte *)resource + resource_field->resource_offset);
						long *new_indexes;
						long element_index;

						match_assert(THIS_FILE, 1675, source_block->definition==resource_field->definition);
						match_assert(THIS_FILE, 1678, dest_block->definition==resource_field->definition);

						new_indexes = (long *)_alloca(source_block->count * sizeof(long));

						for (element_index = 0; element_index < source_block->count; element_index++)
						{
							switch (resource_field->type)
							{
								case _scenario_resource_field_append_block:
								{
									new_indexes[element_index] = dest_block->count + element_index;
									break;
								}
								case _scenario_resource_field_master_block:
								{
									new_indexes[element_index] = tag_block_find_element(dest_block, source_block, element_index);
									break;
								}
								default:
								{
									match_vwarn(THIS_FILE, 1698, false, NULL);
								}
							}
						}

						tag_block_indexes_adjust(resource_index, source_block, new_indexes, source_block->count);
						break;
					}
				}
			}

			previous_resource_type_check = 0;

			for (field_index = 0; fields[field_index].type != _scenario_resource_field_terminator; field_index++)
			{
				scenario_resource_field_definition const *resource_field = &fields[field_index];
				void *source;
				void *dest;

				match_assert(THIS_FILE, 1717, resource_field->type>=previous_resource_type_check);
				previous_resource_type_check = resource_field->type;

				source = (byte *)resource + resource_field->resource_offset;
				dest = (byte *)scenario + resource_field->scenario_offset;

				switch (resource_field->type)
				{
					case _scenario_resource_field_replace_block:
					{
						tag_block *source_block = (tag_block *)source;
						tag_block *dest_block = (tag_block *)dest;

						match_assert(THIS_FILE, 1729, source_block->definition==resource_field->definition);
						match_assert(THIS_FILE, 1732, dest_block->definition==resource_field->definition);

						tag_block_delete_all_elements(dest_block);
						duplicate_recursive_tag_block_elements(source_block, dest_block);
						break;
					}
					case _scenario_resource_field_replace_data:
					{
						tag_data *source_data = (tag_data *)source;
						tag_data *dest_data = (tag_data *)dest;
						tag_field temp_field;

						match_assert(THIS_FILE, 1743, source_data->definition==resource_field->definition);
						match_assert(THIS_FILE, 1746, dest_data->definition==resource_field->definition);

						temp_field.name = "";
						temp_field.type = _field_data;
						temp_field.definition = source_data->definition;
						tag_field_copy(&temp_field, dest_data, source_data);

						tag_data_definition *data_definition = dest_data->definition;

						if (data_definition->copy_data)
						{
							data_definition->copy_data(scenario, dest_data->address, dest_data->address, dest_data->size, 0);
						}
						break;
					}
					case _scenario_resource_field_append_block:
					{
						tag_block *source_block = (tag_block *)source;
						tag_block *dest_block = (tag_block *)dest;

						match_assert(THIS_FILE, 1769, source_block->definition==resource_field->definition);
						match_assert(THIS_FILE, 1772, dest_block->definition==resource_field->definition);

						duplicate_recursive_tag_block_elements(source_block, dest_block);
						break;
					}
					case _scenario_resource_field_master_block:
					{
						break;
					}
					default:
					{
						match_vwarn(THIS_FILE, 1783, false, NULL);
					}
				}
			}

			tag_unload(resource_index);
			success = true;
		}
		else
		{
			error(_error_silent, "missing scenario resource '%s'", tag_group_get(definition->group_tag)->name);
		}
	}

	return success;
}

char const *scenario_get_scenario_resource_name(scenario_resource_type type)
{
	char const *name = "<unknown type>";

	if (IN_RANGE(type, 0, NUMBER_OF_SCENARIO_RESOURCE_TYPES - 1))
	{
		name = scenario_resource_names[type];
	}

	return name;
}

bool scenario_resource_make_valid_for_scenario(long scenario_index)
{
	scenario *scenario = scenario_get(scenario_index);

	if (!tag_file_read_only(tag_get_group_tag(scenario_index), tag_get_name(scenario_index)) && !scenario->scenario_resources.count)
	{
		tag_block_add_element(&scenario->scenario_resources);
	}

	return scenario->scenario_resources.count > 0;
}

void scenario_initialize_resource_state(s_scenario_split_resource_state *state)
{
	tag_block_initialize(&state->resources, &scenario_resources_block);
}

void scenario_save_resource_state(long scenario_index, s_scenario_split_resource_state *state)
{
	scenario *scenario = scenario_get(scenario_index);

	tag_block_delete_all_elements(&state->resources);
	duplicate_recursive_tag_block_elements(&scenario->scenario_resources, &state->resources);
}

void scenario_restore_resource_state(long scenario_index, s_scenario_split_resource_state const *state)
{
	scenario *scenario = scenario_get(scenario_index);

	tag_block_delete_all_elements(&scenario->scenario_resources);
	duplicate_recursive_tag_block_elements(&state->resources, &scenario->scenario_resources);
}

void scenario_destroy_resource_state(s_scenario_split_resource_state *state)
{
	tag_block_delete_all_elements(&state->resources);
}

bool scenario_unsplit_resources(long scenario_index)
{
	tag_block_delete_all_elements(&scenario_get(scenario_index)->scenario_resources);

	return true;
}

bool scenario_has_split_resources(long scenario_index)
{
	return scenario_get(scenario_index)->scenario_resources.count > 0;
}

scenario_ai_resource_type scenario_get_active_ai_type(void)
{
	return (scenario_ai_resource_type)default_scenario_ai_type;
}

char const *scenario_get_ai_type_name(scenario_ai_resource_type type)
{
	char const *name = "<invalid scenario ai resource>";

	if (IN_RANGE(type, 0, k_number_of_scenario_ai_types - 1))
	{
		name = scenario_ai_resource_names[type];
	}

	return name;
}

bool scenario_load_scenario_resources_for_editing(long scenario_index)
{
	bool success = true;

	if (scenario_has_split_scenario_resources(scenario_index))
	{
		scenario *scenario = scenario_get(scenario_index);
		scenario_resources_definition *resources = TAG_BLOCK_GET_ELEMENT(&scenario->scenario_resources, 0, scenario_resources_definition);
		long count;
		long type;

		tag_block_delete_all_elements(&scenario->object_names);
		tag_block_delete_all_elements(&scenario->environment_objects);

		count = MIN(resources->references.count, NUMBER_OF_SCENARIO_RESOURCE_TYPES);

		for (type = 0; type < count; type++)
		{
			tag_reference *reference = TAG_BLOCK_GET_ELEMENT(&resources->references, type, tag_reference);
			bool loaded;

			reference->index = tag_load(reference->group_tag, reference->name, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_without_children_bit));
			loaded = reference->index != NONE;

			if (!loaded)
			{
				error(_error_silent, "### WARNING scenario '%s' resource failed to load", scenario_get_scenario_resource_name((scenario_resource_type)type));
			}

			success = success && loaded;
		}
	}

	return success;
}

static bool tag_block_match_element_recursive(tag_field const *fields, void *element0, void *element1)
{
	bool match = true;
	tag_field_scan_state state;

	tag_field_scan_state_new(&state, fields, element0);
	tag_field_scan_state_add_all_field_types(&state);

	while (match && tag_field_scan(&state))
	{
		long offset = (byte *)state.address - (byte *)element0;
		void *address0 = (byte *)element0 + offset;
		void *address1 = (byte *)element1 + offset;

		switch (state.field->type)
		{
			case _field_block:
			{
				tag_block *block0 = (tag_block *)address0;
				tag_block *block1 = (tag_block *)address1;

				match = false;

				if (block0->count == block1->count)
				{
					long count = block0->count;
					long index;

					for (index = 0; index < count; index++)
					{
						if (!tag_block_match_element_recursive(block0->definition->current_field_set->field_ptr, tag_block_get_element(block0, index), tag_block_get_element(block1, index)))
						{
							break;
						}
					}

					match = index == count;
				}
				break;
			}
			case _field_tag_reference:
			{
				tag_reference *reference0 = (tag_reference *)address0;
				tag_reference *reference1 = (tag_reference *)address1;

				match = reference0->group_tag == reference1->group_tag
					&& reference0->name_length == reference1->name_length
					&& !strncmp(reference0->name, reference1->name, reference1->name_length);
				break;
			}
			case _field_pad:
			case _field_custom:
			{
				break;
			}
			default:
			{
				match = csmemcmp(address0, address1, tag_field_size(state.field)) == 0;
			}
		}
	}

	return match;
}

static long tag_block_find_element(tag_block *block, tag_block *source_block, long source_index)
{
	void *source_element;
	long index;

	match_assert(THIS_FILE, 1805, block->definition==source_block->definition);

	source_element = tag_block_get_element(source_block, source_index);

	for (index = 0; index < block->count; index++)
	{
		if (tag_block_match_element_recursive(block->definition->current_field_set->field_ptr, tag_block_get_element(block, index), source_element))
		{
			break;
		}
	}

	return index == block->count ? NONE : index;
}

bool scenario_merge_scenario_resources(long scenario_index)
{
	bool success = true;

	if (scenario_has_split_scenario_resources(scenario_index))
	{
		scenario *scenario = scenario_get(scenario_index);
		scenario_resources_definition *resources = TAG_BLOCK_GET_ELEMENT(&scenario->scenario_resources, 0, scenario_resources_definition);
		long count;
		long type;

		tag_block_delete_all_elements(&scenario->object_names);
		tag_block_delete_all_elements(&scenario->environment_objects);

		count = resources->references.count;

		for (type = 0; type < count; type++)
		{
			bool loaded = scenario_resource_load(scenario_index, resources, (scenario_resource_type)type);

			if (!loaded)
			{
				error(_error_silent, "### WARNING scenario '%s' resource failed to load", scenario_get_scenario_resource_name((scenario_resource_type)type));
			}

			success = success && loaded;
		}
	}

	return success;
}

static int __cdecl alphabetize_file_references(void const *element0, void const *element1)
{
	char n1[k_maximum_filename_length];
	char n2[k_maximum_filename_length];

	file_reference_get_name((file_reference const *)element0, FLAG(_name_filename_bit), n1);
	file_reference_get_name((file_reference const *)element1, FLAG(_name_filename_bit), n2);

	return csstricmp(n1, n2);
}

static bool create_hs_source_file(file_reference *file, char const *name, tag_reference *reference)
{
	bool success = false;

	tag_reference_set(reference, HS_SOURCE_FILE_TAG, name);

	if (!tag_file_exists(HS_SOURCE_FILE_TAG, name))
	{
		reference->index = tag_new(HS_SOURCE_FILE_TAG, name);

		if (reference->index != NONE)
		{
			hs_source_file *source_file = (hs_source_file *)tag_get(HS_SOURCE_FILE_TAG, reference->index);

			success = hs_initialize_source_file(source_file, file) && tag_save(reference->index);
		}
	}
	else
	{
		success = true;
	}

	return success;
}

bool scenario_merge_hs_source(long scenario_index)
{
	bool success = true;
	scenario *scenario = scenario_get(scenario_index);

	if (scenario_has_split_hs_source(scenario_index))
	{
		tag_block *script_sources = &TAG_BLOCK_GET_ELEMENT(&scenario->scenario_resources, 0, scenario_resources_definition)->script_sources;
		long count = script_sources->count;
		long source_index;

		tag_block_delete_all_elements(&scenario->hs_source_files);

		for (source_index = 0; source_index < count; source_index++)
		{
			tag_reference *reference = TAG_BLOCK_GET_ELEMENT(script_sources, source_index, tag_reference);

			if (reference->index != NONE || resolve_tag_reference(reference))
			{
				long new_index = tag_block_add_element(&scenario->hs_source_files);
				tag_block *source_block = tag_get_root_block(reference->index);

				if (new_index == NONE || !duplicate_recursive_tag_block(source_block, 0, &scenario->hs_source_files, new_index))
				{
					success = false;
					error(_error_silent, "couldn't merge script files");
					break;
				}

				console_printf("loaded script '%s'", tag_name_strip_path(reference->name));

				if (get_runtime_platform_type() == _runtime_platform_xbox)
				{
					tag_unload(reference->index);
					reference->index = NONE;
				}
			}
			else
			{
				error(_error_silent, "### WARNING missing script file '%s'", tag_name_strip_path(reference->name));
			}
		}
	}

	if (success)
	{
		hs_scenario_clean(scenario);
	}

	return success;
}

bool scenario_unsplit_hs_source(long scenario_index)
{
	if (scenario_has_split_hs_source(scenario_index))
	{
		scenario *scenario = scenario_get(scenario_index);
		scenario_resources_definition *resources = TAG_BLOCK_GET_ELEMENT(&scenario->scenario_resources, 0, scenario_resources_definition);

		tag_block_delete_all_elements(&resources->script_sources);
	}

	return true;
}

bool scenario_add_hs_source(long scenario_index, char const *name)
{
	bool success = false;
	scenario *scenario = scenario_get(scenario_index);

	if (scenario->scenario_resources.count)
	{
		tag_block *script_sources = &TAG_BLOCK_GET_ELEMENT(&scenario->scenario_resources, 0, scenario_resources_definition)->script_sources;

		if (script_sources->count >= 1)
		{
			file_reference script_file;
			char script_file_path[k_maximum_filename_length];
			char scripts_directory[k_maximum_filename_length];

			file_reference_create_from_path(&script_file, name, false);
			file_reference_get_name(&script_file, FLAG(_name_directory_bit), script_file_path);

			sprintf(scripts_directory, "data\\%s", tag_get_name(scenario_index));
			sprintf(strrchr(scripts_directory, '\\') + 1, "scripts");

			if (csstricmp(scripts_directory, script_file_path) == 0)
			{
				char script_file_path_and_name[k_maximum_filename_length];
				char local_script_file_name[k_maximum_filename_length];
				long count;
				long index;
				long new_index;
				bool duplicate = false;

				file_reference_get_name(&script_file, FLAG(_name_directory_bit) | FLAG(_name_filename_bit), script_file_path_and_name);
				file_reference_get_name(&script_file, FLAG(_name_filename_bit), local_script_file_name);

				count = script_sources->count;

				/* the first are the global scripts */
				for (index = 1; index < count; index++)
				{
					tag_reference *reference = TAG_BLOCK_GET_ELEMENT(script_sources, index, tag_reference);
					int comparison = csstricmp(tag_name_strip_path(reference->name), local_script_file_name);

					if (comparison > 0)
					{
						break;
					}

					if (comparison == 0)
					{
						duplicate = true;
						break;
					}
				}

				if (!duplicate)
				{
					new_index = tag_block_insert_element(script_sources, index);

					success = new_index != NONE && create_hs_source_file(&script_file, script_file_path_and_name + strlen("data\\"), TAG_BLOCK_GET_ELEMENT(script_sources, new_index, tag_reference));

					if (!success && new_index != NONE)
					{
						error(_error_silent, "couldn't add another script file");
						tag_block_delete_element(script_sources, new_index);
					}
				}
				else
				{
					error(_error_silent, "script '%s' already part of scenario", tag_name_strip_path(local_script_file_name));
				}
			}
			else
			{
				error(_error_silent, "script '%s' is not in the right place", name);
			}
		}
		else
		{
			error(_error_silent, "scripts haven't been split");
		}
	}
	else
	{
		error(_error_silent, "scripts haven't been split");
	}

	return success;
}

bool scenario_rebuild_hs_source(long scenario_index)
{
	bool success = true;
	scenario *scenario = scenario_get(scenario_index);
	char name[k_maximum_filename_length];
	file_reference scripts_directory;
	file_reference globals_directory;

	sprintf(name, "data\\%s", tag_get_name(scenario_index));
	sprintf(strrchr(name, '\\') + 1, "scripts");
	file_reference_create_from_path(&scripts_directory, name, true);
	file_reference_create_from_path(&globals_directory, "data\\globals", true);

	if (!scenario_has_split_hs_source(scenario_index))
	{
		tag_block *source_files = &scenario->hs_source_files;
		file_reference files[k_maximum_hs_source_files_per_scenario];
		long file_count;
		short file_index;

		tag_block_delete_all_elements(source_files);

		file_reference_create_from_path(&files[0], "data\\globals\\global_scripts.hsc", false);
		file_count = (short)find_files(0, &scripts_directory, k_maximum_hs_source_files_per_scenario - 1, &files[1]);
		qsort(&files[1], file_count, sizeof(file_reference), alphabetize_file_references);
		for (file_index = 0; file_index < file_count + 1; file_index++)
		{
			file_reference *file = &files[file_index];

			file_reference_get_name(file, FLAG(_name_extension_bit), name);

			if (strcmp(name, "hsc") == 0)
			{
				long source_index = tag_block_add_element(source_files);

				if (source_index != NONE)
				{
					hs_source_file *source_file = TAG_BLOCK_GET_ELEMENT(source_files, source_index, hs_source_file);

					if (!hs_initialize_source_file(source_file, file))
					{
						if (file_index == 0)
						{
							csstrnzcpy(source_file->name, "global_scripts", sizeof(source_file->name));
							tag_data_resize(&source_file->source, 1);
							*(char *)tag_data_get_pointer(&source_file->source, 0, 1) = '\0';
						}
						else
						{
							tag_block_delete_element(source_files, source_index);
						}

						if (file_index == 0)
						{
							file_exists(&files[0]);
						}
					}
				}
			}
		}
	}
	else
	{
		tag_block *script_sources = &TAG_BLOCK_GET_ELEMENT(&scenario->scenario_resources, 0, scenario_resources_definition)->script_sources;
		long count = script_sources->count;
		long source_index;

		for (source_index = 0; source_index < count; source_index++)
		{
			tag_reference *reference = TAG_BLOCK_GET_ELEMENT(script_sources, source_index, tag_reference);

			if (reference->index != NONE && !tag_file_read_only(reference->group_tag, reference->name))
			{
				hs_source_file *source_file = (hs_source_file *)tag_get(HS_SOURCE_FILE_TAG, reference->index);
				bool rebuilt = hs_rebuild_source_file(source_file, source_index == 0 ? &globals_directory : &scripts_directory) && tag_save(reference->index);

				success = success && rebuilt;

				if (rebuilt)
				{
					console_printf("rebuilt '%s' successfully", tag_name_strip_path(reference->name));
				}
				else
				{
					error(_error_silent, "couldn't recompile source file '%s'", tag_name_strip_path(reference->name));
				}
			}
		}

		if (success)
		{
			success = scenario_merge_hs_source(scenario_index);
		}
	}

	return success;
}

bool scenario_split_hs_source(long scenario_index)
{
	bool success = false;

	if (!tag_file_read_only(tag_get_group_tag(scenario_index), tag_get_name(scenario_index)))
	{
		scenario *scenario = scenario_get(scenario_index);

		if (scenario_resource_make_valid_for_scenario(scenario_index))
		{
			tag_block *script_sources = &TAG_BLOCK_GET_ELEMENT(&scenario->scenario_resources, 0, scenario_resources_definition)->script_sources;

			if (!script_sources->count)
			{
				tag_block *source_files = &scenario->hs_source_files;
				char directory[k_maximum_filename_length];
				long count;
				long source_index;

				tag_block_resize(script_sources, source_files->count);
				count = script_sources->count;

				strcpy(directory, tag_get_name(scenario_index));
				strcpy(strrchr(directory, '\\') + 1, "scripts");

				for (source_index = 0; source_index < count; source_index++)
				{
					tag_reference *reference = TAG_BLOCK_GET_ELEMENT(script_sources, source_index, tag_reference);
					hs_source_file *source_file = TAG_BLOCK_GET_ELEMENT(source_files, source_index, hs_source_file);
					char script_path[k_maximum_filename_length];

					if (source_index == 0)
					{
						strcpy(script_path, "globals\\global_scripts");
					}
					else
					{
						strcpy(script_path, directory);
						strcat(script_path, "\\");
						strcat(script_path, source_file->name);
					}

					tag_reference_set(reference, HS_SOURCE_FILE_TAG, script_path);

					if (!resolve_tag_reference(reference))
					{
						if (source_index == 0 && source_file->source.size <= 1)
						{
							error(_error_silent, "couldn't find global script resource");
							success = true;
						}
						else
						{
							reference->index = tag_new(reference->group_tag, reference->name);

							if (reference->index != NONE)
							{
								tag_block *root_block = tag_get_root_block(reference->index);
								bool created = duplicate_recursive_tag_block(&scenario->hs_source_files, source_index, root_block, 0) && tag_save(reference->index);

								success = created || source_index == 0;

								if (created)
								{
									console_printf("successfully split out script '%s'", tag_name_strip_path(script_path));
								}
								else
								{
									console_printf("### WARNING could not create script tag for '%s'", tag_name_strip_path(script_path));
								}
							}
							else
							{
								error(_error_silent, "couldn't add another scripted resource file");
							}
						}
					}
					else
					{
						console_printf("found existing script tag '%s'", tag_name_strip_path(script_path));
						success = true;
					}
				}

				if (!success)
				{
					error(_error_silent, "couldn't split out scripts");
					tag_block_delete_all_elements(script_sources);
				}
			}
			else
			{
				error(_error_silent, "scripts already split out");
			}
		}
	}
	else
	{
		error(_error_silent, "can't split scripts; scenario is read only");
	}

	if (success)
	{
		scenario_rebuild_hs_source(scenario_index);
	}

	return success;
}

static bool block_is_ai_struct_block(tag_block_definition const *definition)
{
	bool result = false;
	unsigned long index;

	for (index = 0; index < NUMBEROF(split_ai_recursive_blocks); index++)
	{
		if (split_ai_recursive_blocks[index] == definition)
		{
			result = true;
			break;
		}
	}

	return result;
}

static bool scenario_update_split_ai_recursive(long scenario_index, long ai_resource_index, tag_block *scenario_block, tag_block *resource_block, split_ai_action action)
{
	bool success = true;
	c_tag_field_scanner scenario_ai_block_scanner(scenario_block->definition->current_field_set->field_ptr, scenario_block->address);

	scenario_ai_block_scanner.add_scan_type(_field_block);

	while (scenario_ai_block_scanner.next())
	{
		tag_block_definition const *block_definition = (tag_block_definition const *)scenario_ai_block_scanner.definition();
		c_tag_field_scanner ai_resource_block_scanner(resource_block->definition->current_field_set->field_ptr, resource_block->address);

		ai_resource_block_scanner.add_scan_type(_field_block);

		while (ai_resource_block_scanner.next())
		{
			if (ai_resource_block_scanner.definition() == block_definition)
			{
				if (block_is_ai_struct_block(block_definition) && (action == _split_ai_action_append || (scenario_block->count && action == _split_ai_action_adjust_indexes)))
				{
					tag_block *block = (tag_block *)scenario_ai_block_scanner.address();

					if (((tag_block *)ai_resource_block_scanner.address())->count > 0)
					{
						match_assert(THIS_FILE, 2649, block_definition->maximum_element_count==1);

						tag_block_resize(block, 1);
						success = scenario_update_split_ai_recursive(scenario_index, ai_resource_index, (tag_block *)scenario_ai_block_scanner.address(), (tag_block *)ai_resource_block_scanner.address(), action);
					}
				}
				else
				{
					success = scenario_handle_split_ai_action(scenario_index, ai_resource_index, (tag_block *)scenario_ai_block_scanner.address(), (tag_block *)ai_resource_block_scanner.address(), action);
				}

				if (!success)
				{
					error(_error_silent, "### ERROR couldn't copy ai block '%s'", ai_resource_block_scanner.name());
					break;
				}
			}
		}
	}

	return success;
}

static bool scenario_update_split_ai(long scenario_index, long ai_resource_index, split_ai_action action)
{
	match_assert(THIS_FILE, 2689, scenario_index!=NONE);
	match_assert(THIS_FILE, 2690, ai_resource_index!=NONE);

	return scenario_update_split_ai_recursive(scenario_index, ai_resource_index, tag_get_root_block(scenario_index), tag_get_root_block(ai_resource_index), action);
}

static bool scenario_handle_split_ai_action(long scenario_index, long ai_resource_index, tag_block *scenario_block, tag_block *ai_resource_block, split_ai_action action)
{
	bool success = false;

	switch (action)
	{
		case _split_ai_action_load:
		{
			tag_block_delete_all_elements(scenario_block);
			success = duplicate_recursive_tag_block_elements(ai_resource_block, scenario_block);
			break;
		}
		case _split_ai_action_save:
		{
			tag_block_delete_all_elements(ai_resource_block);
			success = duplicate_recursive_tag_block_elements(scenario_block, ai_resource_block);
			break;
		}
		case _split_ai_action_adjust_indexes:
		{
			if (scenario_block->count && ai_resource_block->count)
			{
				long *new_indexes = (long *)_alloca(ai_resource_block->count * sizeof(long));
				short element_index;

				for (element_index = 0; element_index < ai_resource_block->count; element_index++)
				{
					new_indexes[element_index] = scenario_block->count + element_index;
				}

				tag_block_indexes_adjust(ai_resource_index, ai_resource_block, new_indexes, ai_resource_block->count);
			}

			success = true;
			break;
		}
		case _split_ai_action_append:
		{
			success = duplicate_recursive_tag_block_elements(ai_resource_block, scenario_block);
			break;
		}
		default:
		{
			match_vassert(THIS_FILE, 2745, false, "unsupported split_ai_action");
		}
	}

	return success;
}

bool scenario_has_split_scenario_resources(long scenario_index)
{
	return scenario_get(scenario_index)->scenario_resources.count > 0
		&& TAG_BLOCK_GET_ELEMENT(&scenario_get(scenario_index)->scenario_resources, 0, scenario_resources_definition)->references.count > 0;
}

bool scenario_has_split_hs_source(long scenario_index)
{
	scenario *scenario = scenario_get(scenario_index);

	return scenario_get(scenario_index)->scenario_resources.count > 0
		&& TAG_BLOCK_GET_ELEMENT(&scenario->scenario_resources, 0, scenario_resources_definition)->script_sources.count;
}

bool scenario_has_split_ai_resources(long scenario_index)
{
	scenario *scenario = scenario_get(scenario_index);

	return scenario_get(scenario_index)->scenario_resources.count > 0
		&& TAG_BLOCK_GET_ELEMENT(&scenario->scenario_resources, 0, scenario_resources_definition)->ai_resources.count;
}

bool scenario_active_ai_resource_editable(long scenario_index)
{
	bool editable = true;

	if (scenario_has_split_ai_resources(scenario_index))
	{
		scenario *scenario = scenario_get(scenario_index);
		scenario_resources_definition *resources = TAG_BLOCK_GET_ELEMENT(&scenario->scenario_resources, 0, scenario_resources_definition);

		if (default_scenario_ai_type < resources->ai_resources.count)
		{
			tag_reference *reference = TAG_BLOCK_GET_ELEMENT(&resources->ai_resources, default_scenario_ai_type, tag_reference);

			editable = !tag_file_read_only(reference->group_tag, reference->name);
		}
	}

	return editable;
}

bool scenario_set_active_ai_resource(long scenario_index, scenario_ai_resource_type type)
{
	bool success = false;

	if (IN_RANGE(type, 0, k_number_of_scenario_ai_types - 1) && scenario_has_split_ai_resources(scenario_index))
	{
		scenario *scenario = scenario_get(scenario_index);
		scenario_resources_definition *resources = TAG_BLOCK_GET_ELEMENT(&scenario->scenario_resources, 0, scenario_resources_definition);

		if (type < resources->ai_resources.count)
		{
			tag_reference *reference = TAG_BLOCK_GET_ELEMENT(&resources->ai_resources, type, tag_reference);

			if (resolve_tag_reference(reference))
			{
				success = scenario_update_split_ai(scenario_index, reference->index, _split_ai_action_load);
				tag_unload(reference->index);
			}

			if (success)
			{
				default_scenario_ai_type = type;
			}
			else
			{
				error(_error_silent, "couldn't load ai resource");
			}
		}
		else
		{
			error(_error_silent, "ai resource type '%d' out of range", type);
		}
	}

	return success;
}

bool scenario_save_ai_resource(long scenario_index, scenario_ai_resource_type type)
{
	bool success = false;

	if (IN_RANGE(type, 0, k_number_of_scenario_ai_types - 1))
	{
		if (scenario_has_split_ai_resources(scenario_index))
		{
			long ai_resource_index = tag_new(SCENARIO_AI_RESOURCE_TAG, "");

			if (ai_resource_index != NONE)
			{
				success = scenario_update_split_ai(scenario_index, ai_resource_index, _split_ai_action_save);

				if (success)
				{
					scenario *scenario = scenario_get(scenario_index);
					scenario_resources_definition *resources = TAG_BLOCK_GET_ELEMENT(&scenario->scenario_resources, 0, scenario_resources_definition);

					if (type < resources->ai_resources.count)
					{
						tag_reference *reference = TAG_BLOCK_GET_ELEMENT(&resources->ai_resources, type, tag_reference);
						long loaded_index = tag_loaded_exact(reference->group_tag, reference->name);

						if (loaded_index != NONE)
						{
							tag_unload(loaded_index);
						}

						success = tag_rename(ai_resource_index, reference->name) && tag_save(ai_resource_index);

						if (!success)
						{
							error(_error_silent, "couldn't save ai resource");
						}
					}
					else
					{
						error(_error_silent, "ai resource type '%d' out of range", type);
					}
				}
				else
				{
					error(_error_silent, "problem updating ai resource", type);
				}

				tag_unload(ai_resource_index);
			}
		}
	}

	return success;
}

bool scenario_split_ai_resources(long scenario_index, scenario_ai_resource_type type)
{
	bool success = false;

	bool valid = IN_RANGE(type, 0, k_number_of_scenario_ai_types - 1) && scenario_resource_make_valid_for_scenario(scenario_index);

	if (valid)
	{
		bool scenario_exists = tag_exists(tag_get_group_tag(scenario_index), tag_get_name(scenario_index));
		scenario *scenario = scenario_get(scenario_index);
		tag_block *ai_resources = &TAG_BLOCK_GET_ELEMENT(&scenario->scenario_resources, 0, scenario_resources_definition)->ai_resources;

		if (ai_resources->count < k_number_of_scenario_ai_types || !scenario_exists)
		{
			long index = scenario_exists ? ai_resources->count : 0;

			if (tag_block_resize(ai_resources, k_number_of_scenario_ai_types))
			{
				for (; index < k_number_of_scenario_ai_types; index++)
				{
					tag_reference *reference = TAG_BLOCK_GET_ELEMENT(ai_resources, index, tag_reference);
					char const *scenario_name = tag_get_name(scenario_index);
					char ai_resource_name[k_maximum_filename_length];

					csstrnzcpy(ai_resource_name, scenario_name, sizeof(ai_resource_name));

					if (strrchr(ai_resource_name, '\\'))
					{
						*strrchr(ai_resource_name, '\\') = '\0';
					}
					else
					{
						ai_resource_name[0] = '\0';
					}

					csstrnzcat(ai_resource_name, "\\ai_resources\\", sizeof(ai_resource_name));
					csstrnzcat(ai_resource_name, tag_name_strip_path(scenario_name), sizeof(ai_resource_name));
					csstrnzcat(ai_resource_name, "_", sizeof(ai_resource_name));
					csstrnzcat(ai_resource_name, scenario_ai_resource_names[index], sizeof(ai_resource_name));
					tag_reference_set(reference, SCENARIO_AI_RESOURCE_TAG, ai_resource_name);

					if (!resolve_tag_reference(reference))
					{
						reference->index = tag_new(SCENARIO_AI_RESOURCE_TAG, ai_resource_name);

						if (!tag_save(reference->index))
						{
							error(_error_silent, "couldn't save out ai resource '%s'", scenario_ai_resource_names[index]);
						}
					}

					if (reference->index != NONE)
					{
						tag_unload(reference->index);
					}
				}
			}
			else
			{
				error(_error_silent, "couldn't resize ai resource block");
			}
		}

		if (scenario_save_ai_resource(scenario_index, type))
		{
			default_scenario_ai_type = type;
			success = true;
		}
		else
		{
			error(_error_silent, "couldn't save out ai resource");
		}
	}

	return success;
}

bool scenario_merge_ai_resources(long scenario_index, bool for_editing)
{
	if (scenario_has_split_ai_resources(scenario_index))
	{
		if (!for_editing)
		{
			scenario *scenario = scenario_get(scenario_index);
			scenario_resources_definition *resources = TAG_BLOCK_GET_ELEMENT(&scenario->scenario_resources, 0, scenario_resources_definition);
			long type;

			for (type = 0; type < resources->ai_resources.count; type++)
			{
				tag_reference *reference = TAG_BLOCK_GET_ELEMENT(&resources->ai_resources, type, tag_reference);

				if (resolve_tag_reference(reference))
				{
					long ai_resource_index = get_loadable_tag_index(reference->index);

					if (type == 0)
					{
						scenario_update_split_ai(scenario_index, ai_resource_index, _split_ai_action_load);
					}
					else
					{
						scenario_update_split_ai(scenario_index, ai_resource_index, _split_ai_action_adjust_indexes);
						scenario_update_split_ai(scenario_index, ai_resource_index, _split_ai_action_append);
					}

					tag_unload(ai_resource_index);
				}
			}
		}
		else
		{
			scenario_set_active_ai_resource(scenario_index, (scenario_ai_resource_type)default_scenario_ai_type);
		}
	}

	return false;
}
