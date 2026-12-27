/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/runtime_platform.h"
#include "cseries/sort.h"
#include "hs/hs.h"
#include "hs/hs_scenario_definitions.h"
#include "main/console.h"
#include "math/integer_math.h"
#include "memory/array.h"
#include "memory/static_arrays.h"
#include "objects/object_scenario_definitions.h"
#include "scenario/scenario.h"
#include "scenario/scenario_object_definitions.h"
#include "scenario/scenario_resource_definitions.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/files.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_field_values.h"
#include "tag_files/tag_group_dependencies.h"
#include "tag_files/tag_group_editing.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "toolbox/tag_helpers.h"
#include "units/vehicles.h"

#include <malloc.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#ifdef TAG_BUILD

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\scenario\\scenario_resource_definitions.cpp"

#define HS_SOURCE_FILE_TAG 'hsc*'
#define SCENARIO_AI_RESOURCE_TAG 'ai**'

enum
{
	k_maximum_hs_source_files_per_scenario = 8,
	k_maximum_scenario_object_names = 640,
	k_maximum_scenario_editor_folders = SHORT_MAX
};

/* The fields of a resource are sorted by their type. */
enum scenario_resource_field_type
{
	_scenario_resource_block_share = 0,           /* the resource gets the elements of the scenario, not a copy */
	_scenario_resource_block_replace,
	_scenario_resource_data_replace,
	_scenario_resource_block_append,
	_scenario_resource_block_master_by_index,     /* stays in the scenario, the resource only has a copy */
	_scenario_resource_long_replace,
	_scenario_resource_field_terminator
};

enum split_ai_action
{
	_split_ai_delete = 0,
	_split_ai_load,
	_split_ai_save,
	_split_ai_adjust_indexes,
	_split_ai_append,
	NUMBER_OF_SPLIT_AI_ACTIONS
};

/* ---------- types */

struct scenario_resource_reference
{
	tag_reference reference;
};

struct s_hs_source_reference
{
	tag_reference reference;
};

struct s_ai_resource_reference
{
	tag_reference reference;
};

typedef bool (*scenario_resource_match_proc)(void const *element0, void const *element1);

struct scenario_resource_field_definition
{
	scenario_resource_field_type type;
	void const *definition;                       /* tag_block_definition or tag_data_definition */
	long scenario_offset;
	long resource_offset;
	long order;
	scenario_resource_match_proc match;
};

struct s_scenario_ai_resource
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
	tag_block structure_bsp_references;
	tag_block weapon_references;
	tag_block vehicle_references;
	tag_block vehicle_datum_references;
	tag_block mission_dialogue_scenes;
	tag_block flocks;
	tag_block trigger_volume_references;
};

/* While it exists, the tags that are used are no dependencies of the tag that is being loaded. */
class c_tag_group_dependencies_untracked
{
public:
	c_tag_group_dependencies_untracked() :
		m_tag_index(tag_group_dependencies_get_tracked_tag_index())
	{
		tag_group_dependencies_set_tracked_tag_index(NONE);
	}

	~c_tag_group_dependencies_untracked()
	{
		tag_group_dependencies_set_tracked_tag_index(m_tag_index);
	}

private:
	long m_tag_index;
};

struct scenario_resource_private_definition
{
	scenario_resource_type type;
	unsigned long group_tag;
	scenario_resource_field_definition fields[];
};

struct s_scenario_cluster_property
{
	short type;
	short pad;
};

struct s_scenario_cluster_data
{
	tag_reference structure_bsp;
	tag_block background_sounds;
	tag_block sound_environments;
	long structure_bsp_checksum;
	tag_block cluster_centroids;
	tag_block weather_properties;
	tag_block atmospheric_fog_properties;
};

struct scenario_scenery_resource_definition
{
	tag_block object_names;
	tag_block environment_objects;
	tag_block structure_bsp_references;
	tag_block palette;
	tag_block objects;
	long next_object_identifier_salt;
	tag_block crate_palette;
	tag_block crates;
	long next_crate_identifier_salt;
	tag_block editor_folders;
};

struct scenario_objects_resource_definition
{
	tag_block object_names;
	tag_block environment_objects;
	tag_block structure_bsp_references;
	tag_block palette;
	tag_block objects;
	long next_object_identifier_salt;
	tag_block editor_folders;
};

struct scenario_devices_resource_definition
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
	long next_machine_identifier_salt;
	long next_control_identifier_salt;
	long next_light_fixture_identifier_salt;
	tag_block editor_folders;
};

struct scenario_decals_resource_definition
{
	tag_block palette;
	tag_block decals;
};

struct scenario_cinematics_resource_definition
{
	tag_block flags;
	tag_block camera_points;
	tag_block recorded_animations;
};

struct scenario_trigger_volumes_resource_definition
{
	tag_block trigger_volumes;
	tag_block object_names;
};

struct s_scenario_cluster_data_resource
{
	tag_block cluster_data;
	tag_block background_sound_palette;
	tag_block sound_environment_palette;
	tag_block weather_palette;
	tag_block atmospheric_fog_palette;
};

struct s_scenario_comment_flags_resource
{
	tag_block comments;
};

struct s_scenario_decorators_resource
{
	tag_block decorators;
	tag_block decorator_palette;
};

struct s_scenario_structure_lighting_resource
{
	tag_block structure_lighting;
};

/* ---------- prototypes */

bool hs_initialize_source_file(hs_source_file *source_file, s_file_reference *file);
bool hs_rebuild_source_file(hs_source_file *source_file, s_file_reference const *directory);
bool hs_scenario_clean(struct scenario *scenario);
void hs_scenario_get_script_directories(char const *tag_path, char *data_directory, long data_directory_size, char *tag_directory, long tag_directory_size);
void tag_block_references_iterate(long tag_index, tag_block *referenced_block, void (*proc)(tag_field const *field, void *address, tag_block *referenced_block, long tag_index, void *context), void *context);

static bool match_object_names(void const *element0, void const *element1);
static bool match_structure_bsp_references(void const *element0, void const *element1);
static bool match_tag_references(void const *element0, void const *element1);
static bool match_scenario_vehicles(void const *element0, void const *element1);
static bool match_trigger_volumes(void const *element0, void const *element1);
static long get_loadable_tag_index(long tag_index);
static bool create_hs_source_file(s_file_reference *file, char const *name, tag_reference *reference);
static bool block_is_ai_struct_block(tag_block_definition const *definition);
static bool block_is_ai_master_block(tag_block_definition const *definition);
static bool tag_block_match_element_recursive(tag_field const *fields, void *element0, void *element1);
static long tag_block_find_element(tag_block *block, tag_block *source_block, long source_index, scenario_resource_match_proc match);
static void scenario_resource_field_adjust_indexes(struct scenario *scenario, scenario_resource_field_definition const *resource_field, long resource_index, void *resource);
static void scenario_ai_resource_adjust_master_blocks(long scenario_index, long ai_resource_index);
static bool scenario_handle_split_ai_action(long ai_resource_index, tag_block *scenario_block, tag_block *ai_resource_block, split_ai_action action);
static bool scenario_update_split_ai_recursive(long scenario_index, long ai_resource_index, tag_block *scenario_block, tag_block *resource_block, split_ai_action action);
static bool scenario_update_split_ai(long scenario_index, long ai_resource_index, split_ai_action action);

/* ---------- globals */

extern tag_group scenario_group;
extern tag_block_definition decorator_placement_definition_block;
extern tag_block_definition device_group_block;
extern tag_block_definition dont_use_me_scenario_environment_object_block;
extern tag_block_definition editor_comment_block;
extern tag_block_definition g_scenario_editor_folder_block;
extern tag_block_definition hs_source_files_block;
extern tag_block_definition recorded_animation_block;
extern tag_block_definition scenario_atmospheric_fog_palette;
extern tag_block_definition scenario_biped_block;
extern tag_block_definition scenario_biped_palette_block;
extern tag_block_definition scenario_cluster_data_block;
extern tag_block_definition scenario_control_block;
extern tag_block_definition scenario_control_palette_block;
extern tag_block_definition scenario_crate_block;
extern tag_block_definition scenario_crate_palette_block;
extern tag_block_definition scenario_creature_block;
extern tag_block_definition scenario_creature_palette_block;
extern tag_block_definition scenario_cutscene_camera_point_block;
extern tag_block_definition scenario_cutscene_flag_block;
extern tag_block_definition scenario_decal_palette_block;
extern tag_block_definition scenario_decals_block;
extern tag_block_definition scenario_decorator_set_palette_entry_block;
extern tag_block_definition scenario_equipment_block;
extern tag_block_definition scenario_equipment_palette_block;
extern tag_block_definition scenario_light_block;
extern tag_block_definition scenario_light_fixture_block;
extern tag_block_definition scenario_light_fixture_palette_block;
extern tag_block_definition scenario_light_palette_block;
extern tag_block_definition scenario_machine_block;
extern tag_block_definition scenario_machine_palette_block;
extern tag_block_definition scenario_object_names_block;
extern tag_block_definition scenario_scenery_block;
extern tag_block_definition scenario_scenery_palette_block;
extern tag_block_definition scenario_sound_scenery_block;
extern tag_block_definition scenario_sound_scenery_palette_block;
extern tag_block_definition scenario_structure_bsp_spherical_harmonic_lighting_block;
extern tag_block_definition scenario_vehicle_block;
extern tag_block_definition scenario_vehicle_palette_block;
extern tag_block_definition scenario_weapon_block;
extern tag_block_definition scenario_weapon_palette_block;
extern tag_block_definition structure_bsp_background_sound_palette_block;
extern tag_block_definition structure_bsp_sound_environment_palette_block;
extern tag_block_definition structure_bsp_weather_palette_block;
extern tag_block_definition ai_animation_reference_block;
extern tag_block_definition ai_conversation_block;
extern tag_block_definition ai_recording_reference_block;
extern tag_block_definition ai_scene_block;
extern tag_block_definition ai_script_reference_block;
extern tag_block_definition character_palette_block;
extern tag_block_definition cs_script_data_block;
extern tag_block_definition flock_definition_block;
extern tag_block_definition orders_block;
extern tag_block_definition scenario_structure_bsp_reference_block;
extern tag_block_definition scenario_trigger_volume_block;
extern tag_block_definition squad_groups_block;
extern tag_block_definition squads_block;
extern tag_block_definition style_palette_block;
extern tag_block_definition triggers_block;
extern tag_block_definition zone_block;

long default_scenario_ai_type = _scenario_ai_resource0;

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
	"cluster data",
	"comment flags",
	"creatures",
	"structure lighting",
	"decorators"
};

static char const *scenario_ai_resource_names[] =
{
	"master",
	"cinematic"
};

static scenario_resource_private_definition scenery_resource_private_definition =
{
	_scenario_resource_scenery,
	'*cen',
	{
		{ _scenario_resource_block_append, &scenario_object_names_block, offsetof(struct scenario, object_names), offsetof(scenario_scenery_resource_definition, object_names) },
		{ _scenario_resource_block_append, &dont_use_me_scenario_environment_object_block, offsetof(struct scenario, environment_objects), offsetof(scenario_scenery_resource_definition, environment_objects) },
		{ _scenario_resource_block_append, &g_scenario_editor_folder_block, offsetof(struct scenario, editor_folders), offsetof(scenario_scenery_resource_definition, editor_folders) },
		{ _scenario_resource_block_master_by_index, &scenario_structure_bsp_reference_block, offsetof(struct scenario, structure_bsp_references), offsetof(scenario_scenery_resource_definition, structure_bsp_references), 0, match_structure_bsp_references },
		{ _scenario_resource_block_replace, &scenario_scenery_block, offsetof(struct scenario, scenery), offsetof(scenario_scenery_resource_definition, objects) },
		{ _scenario_resource_block_replace, &scenario_scenery_palette_block, offsetof(struct scenario, scenery_palette), offsetof(scenario_scenery_resource_definition, palette) },
		{ _scenario_resource_long_replace, NULL, offsetof(struct scenario, next_object_identifier_salts[6]), offsetof(scenario_scenery_resource_definition, next_object_identifier_salt) },
		{ _scenario_resource_block_replace, &scenario_crate_block, offsetof(struct scenario, crates), offsetof(scenario_scenery_resource_definition, crates) },
		{ _scenario_resource_block_replace, &scenario_crate_palette_block, offsetof(struct scenario, crate_palette), offsetof(scenario_scenery_resource_definition, crate_palette) },
		{ _scenario_resource_long_replace, NULL, offsetof(struct scenario, next_object_identifier_salts[11]), offsetof(scenario_scenery_resource_definition, next_crate_identifier_salt) },
		{ _scenario_resource_field_terminator }
	}
};

static scenario_resource_private_definition biped_resource_private_definition =
{
	_scenario_resource_bipeds,
	'*ipd',
	{
		{ _scenario_resource_block_append, &scenario_object_names_block, offsetof(struct scenario, object_names), offsetof(scenario_objects_resource_definition, object_names) },
		{ _scenario_resource_block_append, &dont_use_me_scenario_environment_object_block, offsetof(struct scenario, environment_objects), offsetof(scenario_objects_resource_definition, environment_objects) },
		{ _scenario_resource_block_append, &g_scenario_editor_folder_block, offsetof(struct scenario, editor_folders), offsetof(scenario_objects_resource_definition, editor_folders) },
		{ _scenario_resource_block_master_by_index, &scenario_structure_bsp_reference_block, offsetof(struct scenario, structure_bsp_references), offsetof(scenario_objects_resource_definition, structure_bsp_references), 0, match_structure_bsp_references },
		{ _scenario_resource_block_replace, &scenario_biped_block, offsetof(struct scenario, bipeds), offsetof(scenario_objects_resource_definition, objects) },
		{ _scenario_resource_block_replace, &scenario_biped_palette_block, offsetof(struct scenario, biped_palette), offsetof(scenario_objects_resource_definition, palette) },
		{ _scenario_resource_long_replace, NULL, offsetof(struct scenario, next_object_identifier_salts[0]), offsetof(scenario_objects_resource_definition, next_object_identifier_salt) },
		{ _scenario_resource_field_terminator }
	}
};

static scenario_resource_private_definition vehicle_resource_private_definition =
{
	_scenario_resource_vehicles,
	'*ehi',
	{
		{ _scenario_resource_block_append, &scenario_object_names_block, offsetof(struct scenario, object_names), offsetof(scenario_objects_resource_definition, object_names) },
		{ _scenario_resource_block_append, &dont_use_me_scenario_environment_object_block, offsetof(struct scenario, environment_objects), offsetof(scenario_objects_resource_definition, environment_objects) },
		{ _scenario_resource_block_append, &g_scenario_editor_folder_block, offsetof(struct scenario, editor_folders), offsetof(scenario_objects_resource_definition, editor_folders) },
		{ _scenario_resource_block_master_by_index, &scenario_structure_bsp_reference_block, offsetof(struct scenario, structure_bsp_references), offsetof(scenario_objects_resource_definition, structure_bsp_references), 0, match_structure_bsp_references },
		{ _scenario_resource_block_replace, &scenario_vehicle_block, offsetof(struct scenario, vehicles), offsetof(scenario_objects_resource_definition, objects) },
		{ _scenario_resource_block_replace, &scenario_vehicle_palette_block, offsetof(struct scenario, vehicle_palette), offsetof(scenario_objects_resource_definition, palette) },
		{ _scenario_resource_long_replace, NULL, offsetof(struct scenario, next_object_identifier_salts[1]), offsetof(scenario_objects_resource_definition, next_object_identifier_salt) },
		{ _scenario_resource_field_terminator }
	}
};

static scenario_resource_private_definition equipment_resource_private_definition =
{
	_scenario_resource_equipment,
	'*qip',
	{
		{ _scenario_resource_block_append, &scenario_object_names_block, offsetof(struct scenario, object_names), offsetof(scenario_objects_resource_definition, object_names) },
		{ _scenario_resource_block_append, &dont_use_me_scenario_environment_object_block, offsetof(struct scenario, environment_objects), offsetof(scenario_objects_resource_definition, environment_objects) },
		{ _scenario_resource_block_append, &g_scenario_editor_folder_block, offsetof(struct scenario, editor_folders), offsetof(scenario_objects_resource_definition, editor_folders) },
		{ _scenario_resource_block_master_by_index, &scenario_structure_bsp_reference_block, offsetof(struct scenario, structure_bsp_references), offsetof(scenario_objects_resource_definition, structure_bsp_references), 0, match_structure_bsp_references },
		{ _scenario_resource_block_replace, &scenario_equipment_block, offsetof(struct scenario, equipment), offsetof(scenario_objects_resource_definition, objects) },
		{ _scenario_resource_block_replace, &scenario_equipment_palette_block, offsetof(struct scenario, equipment_palette), offsetof(scenario_objects_resource_definition, palette) },
		{ _scenario_resource_long_replace, NULL, offsetof(struct scenario, next_object_identifier_salts[3]), offsetof(scenario_objects_resource_definition, next_object_identifier_salt) },
		{ _scenario_resource_field_terminator }
	}
};

static scenario_resource_private_definition weapon_resource_private_definition =
{
	_scenario_resource_weapons,
	'*eap',
	{
		{ _scenario_resource_block_append, &scenario_object_names_block, offsetof(struct scenario, object_names), offsetof(scenario_objects_resource_definition, object_names) },
		{ _scenario_resource_block_append, &dont_use_me_scenario_environment_object_block, offsetof(struct scenario, environment_objects), offsetof(scenario_objects_resource_definition, environment_objects) },
		{ _scenario_resource_block_append, &g_scenario_editor_folder_block, offsetof(struct scenario, editor_folders), offsetof(scenario_objects_resource_definition, editor_folders) },
		{ _scenario_resource_block_master_by_index, &scenario_structure_bsp_reference_block, offsetof(struct scenario, structure_bsp_references), offsetof(scenario_objects_resource_definition, structure_bsp_references), 0, match_structure_bsp_references },
		{ _scenario_resource_block_replace, &scenario_weapon_block, offsetof(struct scenario, weapons), offsetof(scenario_objects_resource_definition, objects) },
		{ _scenario_resource_block_replace, &scenario_weapon_palette_block, offsetof(struct scenario, weapon_palette), offsetof(scenario_objects_resource_definition, palette) },
		{ _scenario_resource_long_replace, NULL, offsetof(struct scenario, next_object_identifier_salts[2]), offsetof(scenario_objects_resource_definition, next_object_identifier_salt) },
		{ _scenario_resource_field_terminator }
	}
};

static scenario_resource_private_definition sound_scenery_resource_private_definition =
{
	_scenario_resource_sound_scenery,
	'*sce',
	{
		{ _scenario_resource_block_append, &scenario_object_names_block, offsetof(struct scenario, object_names), offsetof(scenario_objects_resource_definition, object_names) },
		{ _scenario_resource_block_append, &dont_use_me_scenario_environment_object_block, offsetof(struct scenario, environment_objects), offsetof(scenario_objects_resource_definition, environment_objects) },
		{ _scenario_resource_block_append, &g_scenario_editor_folder_block, offsetof(struct scenario, editor_folders), offsetof(scenario_objects_resource_definition, editor_folders) },
		{ _scenario_resource_block_master_by_index, &scenario_structure_bsp_reference_block, offsetof(struct scenario, structure_bsp_references), offsetof(scenario_objects_resource_definition, structure_bsp_references), 0, match_structure_bsp_references },
		{ _scenario_resource_block_replace, &scenario_sound_scenery_block, offsetof(struct scenario, sound_scenery), offsetof(scenario_objects_resource_definition, objects) },
		{ _scenario_resource_block_replace, &scenario_sound_scenery_palette_block, offsetof(struct scenario, sound_scenery_palette), offsetof(scenario_objects_resource_definition, palette) },
		{ _scenario_resource_long_replace, NULL, offsetof(struct scenario, next_object_identifier_salts[10]), offsetof(scenario_objects_resource_definition, next_object_identifier_salt) },
		{ _scenario_resource_field_terminator }
	}
};

static scenario_resource_private_definition lights_resource_private_definition =
{
	_scenario_resource_lights,
	'*igh',
	{
		{ _scenario_resource_block_append, &scenario_object_names_block, offsetof(struct scenario, object_names), offsetof(scenario_objects_resource_definition, object_names) },
		{ _scenario_resource_block_append, &dont_use_me_scenario_environment_object_block, offsetof(struct scenario, environment_objects), offsetof(scenario_objects_resource_definition, environment_objects) },
		{ _scenario_resource_block_append, &g_scenario_editor_folder_block, offsetof(struct scenario, editor_folders), offsetof(scenario_objects_resource_definition, editor_folders) },
		{ _scenario_resource_block_master_by_index, &scenario_structure_bsp_reference_block, offsetof(struct scenario, structure_bsp_references), offsetof(scenario_objects_resource_definition, structure_bsp_references), 0, match_structure_bsp_references },
		{ _scenario_resource_block_replace, &scenario_light_block, offsetof(struct scenario, lights), offsetof(scenario_objects_resource_definition, objects) },
		{ _scenario_resource_block_replace, &scenario_light_palette_block, offsetof(struct scenario, lights_palette), offsetof(scenario_objects_resource_definition, palette) },
		{ _scenario_resource_field_terminator }
	}
};

static scenario_resource_private_definition devices_resource_private_definition =
{
	_scenario_resource_devices,
	'dgr*',
	{
		{ _scenario_resource_block_append, &scenario_object_names_block, offsetof(struct scenario, object_names), offsetof(scenario_devices_resource_definition, object_names) },
		{ _scenario_resource_block_append, &dont_use_me_scenario_environment_object_block, offsetof(struct scenario, environment_objects), offsetof(scenario_devices_resource_definition, environment_objects) },
		{ _scenario_resource_block_append, &g_scenario_editor_folder_block, offsetof(struct scenario, editor_folders), offsetof(scenario_devices_resource_definition, editor_folders) },
		{ _scenario_resource_block_master_by_index, &scenario_structure_bsp_reference_block, offsetof(struct scenario, structure_bsp_references), offsetof(scenario_devices_resource_definition, structure_bsp_references), 0, match_structure_bsp_references },
		{ _scenario_resource_block_replace, &device_group_block, offsetof(struct scenario, device_groups), offsetof(scenario_devices_resource_definition, device_groups) },
		{ _scenario_resource_block_replace, &scenario_machine_block, offsetof(struct scenario, machines), offsetof(scenario_devices_resource_definition, machines) },
		{ _scenario_resource_block_replace, &scenario_machine_palette_block, offsetof(struct scenario, machine_palette), offsetof(scenario_devices_resource_definition, machine_palette) },
		{ _scenario_resource_block_replace, &scenario_control_block, offsetof(struct scenario, controls), offsetof(scenario_devices_resource_definition, controls) },
		{ _scenario_resource_block_replace, &scenario_control_palette_block, offsetof(struct scenario, control_palette), offsetof(scenario_devices_resource_definition, control_palette) },
		{ _scenario_resource_block_replace, &scenario_light_fixture_block, offsetof(struct scenario, light_fixtures), offsetof(scenario_devices_resource_definition, light_fixtures) },
		{ _scenario_resource_block_replace, &scenario_light_fixture_palette_block, offsetof(struct scenario, light_fixture_palette), offsetof(scenario_devices_resource_definition, light_fixture_palette) },
		{ _scenario_resource_long_replace, NULL, offsetof(struct scenario, next_object_identifier_salts[8]), offsetof(scenario_devices_resource_definition, next_control_identifier_salt) },
		{ _scenario_resource_long_replace, NULL, offsetof(struct scenario, next_object_identifier_salts[7]), offsetof(scenario_devices_resource_definition, next_machine_identifier_salt) },
		{ _scenario_resource_long_replace, NULL, offsetof(struct scenario, next_object_identifier_salts[9]), offsetof(scenario_devices_resource_definition, next_light_fixture_identifier_salt) },
		{ _scenario_resource_field_terminator }
	}
};

static scenario_resource_private_definition decal_resource_private_definition =
{
	_scenario_resource_decals,
	'dec*',
	{
		{ _scenario_resource_block_replace, &scenario_decal_palette_block, offsetof(struct scenario, decal_palette), offsetof(scenario_decals_resource_definition, palette) },
		{ _scenario_resource_block_replace, &scenario_decals_block, offsetof(struct scenario, decals), offsetof(scenario_decals_resource_definition, decals) },
		{ _scenario_resource_field_terminator }
	}
};

static scenario_resource_private_definition cinematic_resource_private_definition =
{
	_scenario_resource_cinematics,
	'cin*',
	{
		{ _scenario_resource_block_replace, &scenario_cutscene_flag_block, offsetof(struct scenario, cutscene_flags), offsetof(scenario_cinematics_resource_definition, flags) },
		{ _scenario_resource_block_replace, &scenario_cutscene_camera_point_block, offsetof(struct scenario, cutscene_camera_points), offsetof(scenario_cinematics_resource_definition, camera_points) },
		{ _scenario_resource_block_replace, &recorded_animation_block, offsetof(struct scenario, recorded_animations), offsetof(scenario_cinematics_resource_definition, recorded_animations) },
		{ _scenario_resource_field_terminator }
	}
};

static scenario_resource_private_definition trigger_volume_resource_private_definition =
{
	_scenario_resource_trigger_volumes,
	'trg*',
	{
		{ _scenario_resource_block_replace, &scenario_trigger_volume_block, offsetof(struct scenario, trigger_volumes), offsetof(scenario_trigger_volumes_resource_definition, trigger_volumes) },
		{ _scenario_resource_block_master_by_index, &scenario_object_names_block, offsetof(struct scenario, object_names), offsetof(scenario_trigger_volumes_resource_definition, object_names), 0, match_object_names },
		{ _scenario_resource_field_terminator }
	}
};

static scenario_resource_private_definition cluster_data_resource_private_definition =
{
	_scenario_resource_cluster_data,
	'clu*',
	{
		{ _scenario_resource_block_replace, &scenario_cluster_data_block, offsetof(struct scenario, cluster_data), offsetof(s_scenario_cluster_data_resource, cluster_data) },
		{ _scenario_resource_block_replace, &structure_bsp_background_sound_palette_block, offsetof(struct scenario, background_sound_palette), offsetof(s_scenario_cluster_data_resource, background_sound_palette) },
		{ _scenario_resource_block_replace, &structure_bsp_sound_environment_palette_block, offsetof(struct scenario, sound_environment_palette), offsetof(s_scenario_cluster_data_resource, sound_environment_palette) },
		{ _scenario_resource_block_replace, &structure_bsp_weather_palette_block, offsetof(struct scenario, weather_palette), offsetof(s_scenario_cluster_data_resource, weather_palette) },
		{ _scenario_resource_block_replace, &scenario_atmospheric_fog_palette, offsetof(struct scenario, atmospheric_fog_palette), offsetof(s_scenario_cluster_data_resource, atmospheric_fog_palette) },
		{ _scenario_resource_field_terminator }
	}
};

static scenario_resource_private_definition comments_resource_private_definition =
{
	_scenario_resource_comment_flags,
	'/**/',
	{
		{ _scenario_resource_block_replace, &editor_comment_block, offsetof(struct scenario, comments), offsetof(s_scenario_comment_flags_resource, comments) },
		{ _scenario_resource_field_terminator }
	}
};

static scenario_resource_private_definition creature_resource_private_definition =
{
	_scenario_resource_creatures,
	'*rea',
	{
		{ _scenario_resource_block_append, &scenario_object_names_block, offsetof(struct scenario, object_names), offsetof(scenario_objects_resource_definition, object_names) },
		{ _scenario_resource_block_append, &dont_use_me_scenario_environment_object_block, offsetof(struct scenario, environment_objects), offsetof(scenario_objects_resource_definition, environment_objects) },
		{ _scenario_resource_block_append, &g_scenario_editor_folder_block, offsetof(struct scenario, editor_folders), offsetof(scenario_objects_resource_definition, editor_folders) },
		{ _scenario_resource_block_master_by_index, &scenario_structure_bsp_reference_block, offsetof(struct scenario, structure_bsp_references), offsetof(scenario_objects_resource_definition, structure_bsp_references), 0, match_structure_bsp_references },
		{ _scenario_resource_block_replace, &scenario_creature_block, offsetof(struct scenario, creatures), offsetof(scenario_objects_resource_definition, objects) },
		{ _scenario_resource_block_replace, &scenario_creature_palette_block, offsetof(struct scenario, creature_palette), offsetof(scenario_objects_resource_definition, palette) },
		{ _scenario_resource_long_replace, NULL, offsetof(struct scenario, next_object_identifier_salts[12]), offsetof(scenario_objects_resource_definition, next_object_identifier_salt) },
		{ _scenario_resource_field_terminator }
	}
};

static scenario_resource_private_definition structure_lighting_resource_private_definition =
{
	_scenario_resource_structure_lighting,
	'sslt',
	{
		{ _scenario_resource_block_replace, &scenario_structure_bsp_spherical_harmonic_lighting_block, offsetof(struct scenario, structure_bsp_lighting), offsetof(s_scenario_structure_lighting_resource, structure_lighting) },
		{ _scenario_resource_field_terminator }
	}
};

static scenario_resource_private_definition decorators_resource_private_definition =
{
	_scenario_resource_decorators,
	'dc*s',
	{
		{ _scenario_resource_block_share, &decorator_placement_definition_block, offsetof(struct scenario, decorators), offsetof(s_scenario_decorators_resource, decorators) },
		{ _scenario_resource_block_replace, &scenario_decorator_set_palette_entry_block, offsetof(struct scenario, decorator_palette), offsetof(s_scenario_decorators_resource, decorator_palette) },
		{ _scenario_resource_field_terminator }
	}
};

TAG_GROUP(scenario_scenery_resource, '*cen', 1, sizeof(struct scenario_scenery_resource_definition), FLAG(_tag_group_can_be_reloaded_bit) | FLAG(_tag_group_is_part_of_scenario_bit) | FLAG(5), NONE, NULL)
{
	{ _field_block, "names", &scenario_object_names_block },
	{ _field_block, "*", &dont_use_me_scenario_environment_object_block },
	{ _field_block, "structure references", &scenario_structure_bsp_reference_block },
	{ _field_block, "palette", &scenario_scenery_palette_block },
	{ _field_block, "objects", &scenario_scenery_block },
	{ _field_long_integer, "next scenery object id salt*" },
	{ _field_block, "palette", &scenario_crate_palette_block },
	{ _field_block, "objects", &scenario_crate_block },
	{ _field_long_integer, "next block object id salt*" },
	{ _field_block, "editor folders*", &g_scenario_editor_folder_block },
	FIELD_TERMINATOR
};

TAG_GROUP(scenario_bipeds_resource, '*ipd', 1, sizeof(struct scenario_objects_resource_definition), FLAG(_tag_group_can_be_reloaded_bit) | FLAG(_tag_group_is_part_of_scenario_bit) | FLAG(5), NONE, NULL)
{
	{ _field_block, "names", &scenario_object_names_block },
	{ _field_block, "*", &dont_use_me_scenario_environment_object_block },
	{ _field_block, "structure references", &scenario_structure_bsp_reference_block },
	{ _field_block, "palette", &scenario_biped_palette_block },
	{ _field_block, "objects", &scenario_biped_block },
	{ _field_long_integer, "next object id salt*" },
	{ _field_block, "editor folders*", &g_scenario_editor_folder_block },
	FIELD_TERMINATOR
};

TAG_GROUP(scenario_vehicles_resource, '*ehi', 1, sizeof(struct scenario_objects_resource_definition), FLAG(_tag_group_can_be_reloaded_bit) | FLAG(_tag_group_is_part_of_scenario_bit) | FLAG(5), NONE, NULL)
{
	{ _field_block, "names", &scenario_object_names_block },
	{ _field_block, "*", &dont_use_me_scenario_environment_object_block },
	{ _field_block, "structure references", &scenario_structure_bsp_reference_block },
	{ _field_block, "palette", &scenario_vehicle_palette_block },
	{ _field_block, "objects", &scenario_vehicle_block },
	{ _field_long_integer, "next object id salt*" },
	{ _field_block, "editor folders*", &g_scenario_editor_folder_block },
	FIELD_TERMINATOR
};

TAG_GROUP(scenario_equipment_resource, '*qip', 1, sizeof(struct scenario_objects_resource_definition), FLAG(_tag_group_can_be_reloaded_bit) | FLAG(_tag_group_is_part_of_scenario_bit) | FLAG(5), NONE, NULL)
{
	{ _field_block, "names", &scenario_object_names_block },
	{ _field_block, "*", &dont_use_me_scenario_environment_object_block },
	{ _field_block, "structure references", &scenario_structure_bsp_reference_block },
	{ _field_block, "palette", &scenario_equipment_palette_block },
	{ _field_block, "objects", &scenario_equipment_block },
	{ _field_long_integer, "next object id salt*" },
	{ _field_block, "editor folders*", &g_scenario_editor_folder_block },
	FIELD_TERMINATOR
};

TAG_GROUP(scenario_weapons_resource, '*eap', 1, sizeof(struct scenario_objects_resource_definition), FLAG(_tag_group_can_be_reloaded_bit) | FLAG(_tag_group_is_part_of_scenario_bit) | FLAG(5), NONE, NULL)
{
	{ _field_block, "names", &scenario_object_names_block },
	{ _field_block, "*", &dont_use_me_scenario_environment_object_block },
	{ _field_block, "structure references", &scenario_structure_bsp_reference_block },
	{ _field_block, "palette", &scenario_weapon_palette_block },
	{ _field_block, "objects", &scenario_weapon_block },
	{ _field_long_integer, "next object id salt*" },
	{ _field_block, "editor folders*", &g_scenario_editor_folder_block },
	FIELD_TERMINATOR
};

TAG_GROUP(scenario_sound_scenery_resource, '*sce', 1, sizeof(struct scenario_objects_resource_definition), FLAG(_tag_group_can_be_reloaded_bit) | FLAG(_tag_group_is_part_of_scenario_bit) | FLAG(5), NONE, NULL)
{
	{ _field_block, "names", &scenario_object_names_block },
	{ _field_block, "*", &dont_use_me_scenario_environment_object_block },
	{ _field_block, "structure references", &scenario_structure_bsp_reference_block },
	{ _field_block, "palette", &scenario_sound_scenery_palette_block },
	{ _field_block, "objects", &scenario_sound_scenery_block },
	{ _field_long_integer, "next object id salt*" },
	{ _field_block, "editor folders*", &g_scenario_editor_folder_block },
	FIELD_TERMINATOR
};

TAG_GROUP(scenario_lights_resource, '*igh', 1, sizeof(struct scenario_objects_resource_definition), FLAG(_tag_group_can_be_reloaded_bit) | FLAG(_tag_group_is_part_of_scenario_bit) | FLAG(5), NONE, NULL)
{
	{ _field_block, "names", &scenario_object_names_block },
	{ _field_block, "*", &dont_use_me_scenario_environment_object_block },
	{ _field_block, "structure references", &scenario_structure_bsp_reference_block },
	{ _field_block, "palette", &scenario_light_palette_block },
	{ _field_block, "objects", &scenario_light_block },
	{ _field_long_integer, "next object id salt*" },
	{ _field_block, "editor folders*", &g_scenario_editor_folder_block },
	FIELD_TERMINATOR
};

TAG_GROUP(scenario_devices_resource, 'dgr*', 1, sizeof(struct scenario_devices_resource_definition), FLAG(_tag_group_can_be_reloaded_bit) | FLAG(_tag_group_is_part_of_scenario_bit) | FLAG(5), NONE, NULL)
{
	{ _field_block, "names", &scenario_object_names_block },
	{ _field_block, "*", &dont_use_me_scenario_environment_object_block },
	{ _field_block, "structure references", &scenario_structure_bsp_reference_block },
	{ _field_block, "device groups", &device_group_block },
	{ _field_block, "machines", &scenario_machine_block },
	{ _field_block, "machine palette", &scenario_machine_palette_block },
	{ _field_block, "controls", &scenario_control_block },
	{ _field_block, "control palette", &scenario_control_palette_block },
	{ _field_block, "light fixtures", &scenario_light_fixture_block },
	{ _field_block, "light fixture palette", &scenario_light_fixture_palette_block },
	{ _field_long_integer, "next machine id salt*" },
	{ _field_long_integer, "next control id salt*" },
	{ _field_long_integer, "next light fixture id salt*" },
	{ _field_block, "editor folders*", &g_scenario_editor_folder_block },
	FIELD_TERMINATOR
};

TAG_GROUP(scenario_decals_resource, 'dec*', 1, sizeof(struct scenario_decals_resource_definition), FLAG(_tag_group_can_be_reloaded_bit) | FLAG(_tag_group_is_part_of_scenario_bit) | FLAG(5), NONE, NULL)
{
	{ _field_block, "palette", &scenario_decal_palette_block },
	{ _field_block, "decals", &scenario_decals_block },
	FIELD_TERMINATOR
};

TAG_GROUP(scenario_cinematics_resource, 'cin*', 1, sizeof(struct scenario_cinematics_resource_definition), FLAG(_tag_group_can_be_reloaded_bit) | FLAG(_tag_group_is_part_of_scenario_bit) | FLAG(5), NONE, NULL)
{
	{ _field_block, "flags", &scenario_cutscene_flag_block },
	{ _field_block, "camera points", &scenario_cutscene_camera_point_block },
	{ _field_block, "recorded animations", &recorded_animation_block },
	FIELD_TERMINATOR
};

TAG_GROUP(scenario_trigger_volumes_resource, 'trg*', 1, sizeof(struct scenario_trigger_volumes_resource_definition), FLAG(_tag_group_can_be_reloaded_bit) | FLAG(_tag_group_is_part_of_scenario_bit) | FLAG(5), NONE, NULL)
{
	{ _field_block, "trigger volumes", &scenario_trigger_volume_block },
	{ _field_block, "object names", &scenario_object_names_block },
	FIELD_TERMINATOR
};

TAG_GROUP(scenario_cluster_data_resource, 'clu*', 1, sizeof(s_scenario_cluster_data_resource), FLAG(_tag_group_can_be_reloaded_bit) | FLAG(_tag_group_is_part_of_scenario_bit) | FLAG(5), NONE, NULL)
{
	{ _field_block, "cluster data", &scenario_cluster_data_block },
	{ _field_block, "background sound palette", &structure_bsp_background_sound_palette_block },
	{ _field_block, "sound environment palette", &structure_bsp_sound_environment_palette_block },
	{ _field_block, "weather palette", &structure_bsp_weather_palette_block },
	{ _field_block, "atmospheric fog palette", &scenario_atmospheric_fog_palette },
	FIELD_TERMINATOR
};

TAG_GROUP_WITH_BLOCK(scenario_hs_source_file, 'hsc*', 1, FLAG(_tag_group_can_be_reloaded_bit) | FLAG(_tag_group_is_part_of_scenario_bit) | FLAG(5), NONE, NULL, hs_source_files_block);

TAG_GROUP(scenario_comments_resource, '/**/', 1, sizeof(s_scenario_comment_flags_resource), FLAG(_tag_group_can_be_reloaded_bit) | FLAG(_tag_group_is_part_of_scenario_bit) | FLAG(5), NONE, NULL)
{
	{ _field_block, "comments", &editor_comment_block },
	FIELD_TERMINATOR
};

TAG_GROUP(scenario_creature_resource, '*rea', 1, sizeof(struct scenario_objects_resource_definition), FLAG(_tag_group_can_be_reloaded_bit) | FLAG(_tag_group_is_part_of_scenario_bit) | FLAG(5), NONE, NULL)
{
	{ _field_block, "names", &scenario_object_names_block },
	{ _field_block, "*", &dont_use_me_scenario_environment_object_block },
	{ _field_block, "structure references", &scenario_structure_bsp_reference_block },
	{ _field_block, "palette", &scenario_creature_palette_block },
	{ _field_block, "objects", &scenario_creature_block },
	{ _field_long_integer, "next object id salt*" },
	{ _field_block, "editor folders*", &g_scenario_editor_folder_block },
	FIELD_TERMINATOR
};

TAG_GROUP(scenario_decorators_resource, 'dc*s', 1, sizeof(s_scenario_decorators_resource), FLAG(_tag_group_can_be_reloaded_bit) | FLAG(_tag_group_is_part_of_scenario_bit) | FLAG(5), NONE, NULL)
{
	{ _field_block, "decorator", &decorator_placement_definition_block },
	{ _field_block, "decorator palette", &scenario_decorator_set_palette_entry_block },
	FIELD_TERMINATOR
};

TAG_GROUP(scenario_structure_lighting_resource, 'sslt', 1, sizeof(s_scenario_structure_lighting_resource), FLAG(_tag_group_can_be_reloaded_bit) | FLAG(_tag_group_is_part_of_scenario_bit) | FLAG(5), NONE, NULL)
{
	{ _field_block, "structure lighting", &scenario_structure_bsp_spherical_harmonic_lighting_block },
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
	&cluster_data_resource_private_definition,
	&comments_resource_private_definition,
	&creature_resource_private_definition,
	&structure_lighting_resource_private_definition,
	&decorators_resource_private_definition
};

/* the first field of each resource that is not merged into the scenario */
static scenario_resource_field_definition const *master_block_start[NUMBER_OF_SCENARIO_RESOURCE_TYPES];

/* blocks of the scenario that the ai refers to; the resource only has copies of them */
static scenario_resource_field_definition const scenario_ai_master_blocks[] =
{
	{ _scenario_resource_block_master_by_index, &scenario_structure_bsp_reference_block, offsetof(struct scenario, structure_bsp_references), offsetof(s_scenario_ai_resource, structure_bsp_references), 0, match_structure_bsp_references },
	{ _scenario_resource_block_master_by_index, &scenario_weapon_palette_block, offsetof(struct scenario, weapon_palette), offsetof(s_scenario_ai_resource, weapon_references), 0, match_tag_references },
	{ _scenario_resource_block_master_by_index, &scenario_vehicle_palette_block, offsetof(struct scenario, vehicle_palette), offsetof(s_scenario_ai_resource, vehicle_references), 0, match_tag_references },
	{ _scenario_resource_block_master_by_index, &scenario_vehicle_block, offsetof(struct scenario, vehicles), offsetof(s_scenario_ai_resource, vehicle_datum_references), 0, match_scenario_vehicles },
	{ _scenario_resource_block_master_by_index, &scenario_trigger_volume_block, offsetof(struct scenario, trigger_volumes), offsetof(s_scenario_ai_resource, trigger_volume_references), 0, match_trigger_volumes }
};

TAG_GROUP(scenario_ai_resource, SCENARIO_AI_RESOURCE_TAG, 1, sizeof(s_scenario_ai_resource), FLAG(_tag_group_can_be_reloaded_bit) | FLAG(_tag_group_is_part_of_scenario_bit) | FLAG(5), NONE, NULL)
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
	{ _field_block, "bsp references", &scenario_structure_bsp_reference_block },
	{ _field_block, "weapon references", &scenario_weapon_palette_block },
	{ _field_block, "vehicle references", &scenario_vehicle_palette_block },
	{ _field_block, "vehicle datum references", &scenario_vehicle_block },
	{ _field_block, "mission dialogue scenes", &ai_scene_block },
	{ _field_block, "flocks", &flock_definition_block },
	{ _field_block, "trigger volume references", &scenario_trigger_volume_block },
	FIELD_TERMINATOR
};

/* blocks of one element, whose own blocks are appended */
static tag_block_definition const *split_ai_recursive_blocks[] =
{
	&cs_script_data_block
};

static TAG_REFERENCE_DEFINITION(scenario_resource_reference_definition, NONE);

static TAG_REFERENCE_DEFINITION(scenario_hs_source_reference_definition, HS_SOURCE_FILE_TAG);

tag_reference_definition scenario_ai_resource_reference_definition = { FLAG(_tag_reference_non_resolving_bit), SCENARIO_AI_RESOURCE_TAG, NULL };

TAG_BLOCK(scenario_resource_reference_block, NUMBER_OF_SCENARIO_RESOURCE_TYPES, sizeof(struct scenario_resource_reference), NULL, NULL, NULL)
{
	{ _field_tag_reference, "reference*", &scenario_resource_reference_definition },
	FIELD_TERMINATOR
};

TAG_BLOCK(scenario_hs_source_reference_block, k_maximum_hs_source_files_per_scenario, sizeof(struct s_hs_source_reference), NULL, NULL, NULL)
{
	{ _field_tag_reference, "reference*", &scenario_hs_source_reference_definition },
	FIELD_TERMINATOR
};

TAG_BLOCK(scenario_ai_resource_reference_block, k_number_of_scenario_ai_types, sizeof(struct s_ai_resource_reference), NULL, NULL, NULL)
{
	{ _field_tag_reference, "reference*", &scenario_ai_resource_reference_definition },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(scenario_resources_block, 1, sizeof(struct scenario_resources_definition), NULL, NULL, NULL)
{
	{ _field_block, "references*", &scenario_resource_reference_block },
	{ _field_block, "script source*", &scenario_hs_source_reference_block },
	{ _field_block, "ai resources*", &scenario_ai_resource_reference_block },
	FIELD_TERMINATOR
};

/* ---------- code */

bool scenario_has_split_resources(struct scenario const *scenario)
{
	return scenario->scenario_resources.count > 0;
}

bool scenario_has_split_scenario_resources(struct scenario const *scenario)
{
	return scenario_has_split_resources(scenario)
		&& TAG_BLOCK_GET_ELEMENT(&scenario->scenario_resources, 0, scenario_resources_definition)->references.count > 0;
}

bool scenario_has_split_hs_source(struct scenario const *scenario)
{
	return scenario_has_split_resources(scenario)
		&& TAG_BLOCK_GET_ELEMENT(&scenario->scenario_resources, 0, scenario_resources_definition)->script_sources.count;
}

bool scenario_has_split_ai_resources(struct scenario const *scenario)
{
	return scenario_has_split_resources(scenario)
		&& TAG_BLOCK_GET_ELEMENT(&scenario->scenario_resources, 0, scenario_resources_definition)->ai_resources.count;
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

scenario_ai_resource_type scenario_get_active_ai_type(void)
{
	return (scenario_ai_resource_type)default_scenario_ai_type;
}

bool scenario_unsplit_resources(long scenario_index)
{
	tag_block_delete_all_elements(&((struct scenario *)tag_get(SCENARIO_GROUP_TAG, scenario_index))->scenario_resources);

	return true;
}

bool scenario_has_split_resources(long scenario_index)
{
	return ((struct scenario *)tag_get(SCENARIO_GROUP_TAG, scenario_index))->scenario_resources.count > 0;
}

bool scenario_has_split_scenario_resources(long scenario_index)
{
	return ((struct scenario *)tag_get(SCENARIO_GROUP_TAG, scenario_index))->scenario_resources.count > 0
		&& TAG_BLOCK_GET_ELEMENT(&((struct scenario *)tag_get(SCENARIO_GROUP_TAG, scenario_index))->scenario_resources, 0, scenario_resources_definition)->references.count > 0;
}

bool scenario_has_split_hs_source(long scenario_index)
{
	struct scenario *scenario = (struct scenario *)tag_get(SCENARIO_GROUP_TAG, scenario_index);

	return ((struct scenario *)tag_get(SCENARIO_GROUP_TAG, scenario_index))->scenario_resources.count > 0
		&& TAG_BLOCK_GET_ELEMENT(&scenario->scenario_resources, 0, scenario_resources_definition)->script_sources.count;
}

bool scenario_has_split_ai_resources(long scenario_index)
{
	struct scenario *scenario = (struct scenario *)tag_get(SCENARIO_GROUP_TAG, scenario_index);

	return ((struct scenario *)tag_get(SCENARIO_GROUP_TAG, scenario_index))->scenario_resources.count > 0
		&& TAG_BLOCK_GET_ELEMENT(&scenario->scenario_resources, 0, scenario_resources_definition)->ai_resources.count;
}

bool scenario_resource_make_valid_for_scenario(long scenario_index)
{
	struct scenario *scenario = (struct scenario *)tag_get(SCENARIO_GROUP_TAG, scenario_index);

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
	struct scenario *scenario = (struct scenario *)tag_get(SCENARIO_GROUP_TAG, scenario_index);

	tag_block_delete_all_elements(&state->resources);
	duplicate_recursive_tag_block_elements(&scenario->scenario_resources, &state->resources);
}

void scenario_restore_resource_state(long scenario_index, s_scenario_split_resource_state const *state)
{
	struct scenario *scenario = (struct scenario *)tag_get(SCENARIO_GROUP_TAG, scenario_index);

	tag_block_delete_all_elements(&scenario->scenario_resources);
	duplicate_recursive_tag_block_elements(&state->resources, &scenario->scenario_resources);
}

void scenario_destroy_resource_state(s_scenario_split_resource_state *state)
{
	tag_block_delete_all_elements(&state->resources);
}

bool scenario_merge_hs_source(long scenario_index)
{
	bool success = true;
	struct scenario *scenario = (struct scenario *)tag_get(SCENARIO_GROUP_TAG, scenario_index);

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
		struct scenario *scenario = (struct scenario *)tag_get(SCENARIO_GROUP_TAG, scenario_index);
		scenario_resources_definition *resources = TAG_BLOCK_GET_ELEMENT(&scenario->scenario_resources, 0, scenario_resources_definition);

		tag_block_delete_all_elements(&resources->script_sources);
	}

	return true;
}

bool scenario_active_ai_resource_editable(long scenario_index)
{
	bool editable = true;

	if (scenario_has_split_ai_resources(scenario_index))
	{
		struct scenario *scenario = (struct scenario *)tag_get(SCENARIO_GROUP_TAG, scenario_index);
		scenario_resources_definition *resources = TAG_BLOCK_GET_ELEMENT(&scenario->scenario_resources, 0, scenario_resources_definition);

		if (default_scenario_ai_type < resources->ai_resources.count)
		{
			tag_reference *reference = TAG_BLOCK_GET_ELEMENT(&resources->ai_resources, default_scenario_ai_type, tag_reference);

			editable = !tag_file_read_only(reference->group_tag, reference->name);
		}
	}

	return editable;
}

static bool match_structure_bsp_references(void const *element0, void const *element1)
{
	scenario_structure_bsp_reference const *reference0 = (scenario_structure_bsp_reference const *)element0;
	scenario_structure_bsp_reference const *reference1 = (scenario_structure_bsp_reference const *)element1;

	return reference0->structure_bsp.group_tag == reference1->structure_bsp.group_tag
		&& reference0->structure_bsp.name_length == reference1->structure_bsp.name_length
		&& !strncmp(reference0->structure_bsp.name, reference1->structure_bsp.name, reference1->structure_bsp.name_length);
}

static bool match_tag_references(void const *element0, void const *element1)
{
	tag_reference const *reference0 = (tag_reference const *)element0;
	tag_reference const *reference1 = (tag_reference const *)element1;

	return reference0->group_tag == reference1->group_tag
		&& reference0->name_length == reference1->name_length
		&& !strncmp(reference0->name, reference1->name, reference1->name_length);
}

static bool match_scenario_vehicles(void const *element0, void const *element1)
{
	return ((s_scenario_vehicle const *)element0)->object.object_identifier.is_equal(&((s_scenario_vehicle const *)element1)->object.object_identifier);
}

static bool match_trigger_volumes(void const *element0, void const *element1)
{
	return ((scenario_trigger_volume const *)element0)->name == ((scenario_trigger_volume const *)element1)->name;
}

static long get_loadable_tag_index(long tag_index)
{
	long loadable_tag_index = tag_index;

	if (get_runtime_platform_type() != _runtime_platform_xbox)
	{
		loadable_tag_index = tag_copy(tag_index);
	}

	match_assert(THIS_FILE, 1743, loadable_tag_index!=NONE);

	tag_load_children(loadable_tag_index);

	return loadable_tag_index;
}

static bool create_hs_source_file(s_file_reference *file, char const *name, tag_reference *reference)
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

static bool block_is_ai_master_block(tag_block_definition const *definition)
{
	bool result = false;
	unsigned long index;

	for (index = 0; index < NUMBEROF(scenario_ai_master_blocks); index++)
	{
		if (scenario_ai_master_blocks[index].definition == definition)
		{
			result = true;
			break;
		}
	}

	return result;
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

static long tag_block_find_element(tag_block *block, tag_block *source_block, long source_index, scenario_resource_match_proc match)
{
	void *source_element;
	long index;

	match_assert(THIS_FILE, 2739, block->definition==source_block->definition);

	source_element = tag_block_get_element(source_block, source_index);

	for (index = 0; index < block->count; index++)
	{
		if ((match && match(tag_block_get_element(block, index), source_element))
			|| tag_block_match_element_recursive(block->definition->current_field_set->field_ptr, tag_block_get_element(block, index), source_element))
		{
			break;
		}
	}

	return index == block->count ? NONE : index;
}

static void scenario_resource_field_adjust_indexes(struct scenario *scenario, scenario_resource_field_definition const *resource_field, long resource_index, void *resource)
{
	void *source = resource;
	tag_block *dest_block = (tag_block *)((byte *)scenario + resource_field->scenario_offset);

	switch (resource_field->type)
	{
	case _scenario_resource_block_append:
	case _scenario_resource_block_master_by_index:
		{
			tag_block *source_block = (tag_block *)((byte *)source + resource_field->resource_offset);
			long *new_indexes;
			long element_index;

			match_assert(THIS_FILE, 1838, source_block->definition==resource_field->definition);
			match_assert(THIS_FILE, 1841, dest_block->definition==resource_field->definition);

			new_indexes = (long *)_alloca(source_block->count * sizeof(long));

			for (element_index = 0; element_index < source_block->count; element_index++)
			{
				switch (resource_field->type)
				{
				case _scenario_resource_block_append:
					new_indexes[element_index] = dest_block->count + element_index;
					break;
				case _scenario_resource_block_master_by_index:
					new_indexes[element_index] = tag_block_find_element(dest_block, source_block, element_index, resource_field->match);
					break;
				default:
					match_vwarn(THIS_FILE, 1861, false, NULL);
					break;
				}
			}

			tag_block_indexes_adjust(resource_index, source_block, new_indexes, source_block->count);
			break;
		}
	}
}

/* ---------- ai resources */

static void scenario_ai_resource_adjust_master_blocks(long scenario_index, long ai_resource_index)
{
	s_scenario_ai_resource *ai_resource = (s_scenario_ai_resource *)tag_get(SCENARIO_AI_RESOURCE_TAG, ai_resource_index);
	struct scenario *scenario = (struct scenario *)tag_get(SCENARIO_GROUP_TAG, scenario_index);
	long field_index;

	for (field_index = 0; field_index < NUMBEROF(scenario_ai_master_blocks); field_index++)
	{
		scenario_resource_field_definition const *resource_field = &scenario_ai_master_blocks[field_index];
		tag_block *resource_block;
		tag_block *scenario_block;

		match_assert(THIS_FILE, 3601, resource_field->type==_scenario_resource_block_master_by_index);

		resource_block = (tag_block *)((byte *)ai_resource + resource_field->resource_offset);
		scenario_block = (tag_block *)((byte *)scenario + resource_field->scenario_offset);

		/* a resource of an older version has no copies */
		if (resource_block->count == 0 && scenario_block->count > 0)
		{
			duplicate_recursive_tag_block_elements(scenario_block, resource_block);
		}

		scenario_resource_field_adjust_indexes(scenario, resource_field, ai_resource_index, ai_resource);
	}
}

static bool scenario_handle_split_ai_action(long ai_resource_index, tag_block *scenario_block, tag_block *ai_resource_block, split_ai_action action)
{
	bool success = false;

	if (action != _split_ai_save && block_is_ai_master_block(scenario_block->definition))
	{
		success = true;
	}
	else
	{
		switch (action)
		{
		case _split_ai_delete:
			tag_block_delete_all_elements(scenario_block);
			success = true;
			break;
		case _split_ai_load:
			tag_block_delete_all_elements(scenario_block);
			success = duplicate_recursive_tag_block_elements(ai_resource_block, scenario_block);
			break;
		case _split_ai_save:
			tag_block_delete_all_elements(ai_resource_block);
			success = duplicate_recursive_tag_block_elements(scenario_block, ai_resource_block);
			break;
		case _split_ai_adjust_indexes:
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
		case _split_ai_append:
			success = duplicate_recursive_tag_block_elements(ai_resource_block, scenario_block);
			break;
		default:
			match_vassert(THIS_FILE, 3823, false, "unsupported split_ai_action");
			break;
		}
	}

	return success;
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
				if (block_is_ai_struct_block(block_definition) && (action == _split_ai_append || (scenario_block->count && action == _split_ai_adjust_indexes)))
				{
					tag_block *block = (tag_block *)scenario_ai_block_scanner.address();

					if (((tag_block *)ai_resource_block_scanner.address())->count > 0)
					{
						match_assert(THIS_FILE, 3693, block_definition->maximum_element_count==1);

						tag_block_resize(block, 1);
						success = scenario_update_split_ai_recursive(scenario_index, ai_resource_index, (tag_block *)scenario_ai_block_scanner.address(), (tag_block *)ai_resource_block_scanner.address(), action);
					}
				}
				else
				{
					success = scenario_handle_split_ai_action(ai_resource_index, (tag_block *)scenario_ai_block_scanner.address(), (tag_block *)ai_resource_block_scanner.address(), action);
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
	match_assert(THIS_FILE, 3733, action!=_split_ai_delete);
	match_assert(THIS_FILE, 3734, scenario_index!=NONE);
	match_assert(THIS_FILE, 3735, ai_resource_index!=NONE);

	if (action != _split_ai_save)
	{
		scenario_ai_resource_adjust_master_blocks(scenario_index, ai_resource_index);
	}

	return scenario_update_split_ai_recursive(scenario_index, ai_resource_index, tag_get_root_block(scenario_index), tag_get_root_block(ai_resource_index), action);
}

bool scenario_delete_split_ai(struct scenario *scenario)
{
	tag_block fake_scenario_block;
	tag_block fake_ai_resource_block;

	tag_block_initialize(&fake_scenario_block, scenario_group.header_block_definition);
	fake_scenario_block.count = 1;
	fake_scenario_block.address = scenario;
	tag_block_initialize(&fake_ai_resource_block, scenario_ai_resource_group.header_block_definition);

	return scenario_update_split_ai_recursive(NONE, NONE, &fake_scenario_block, &fake_ai_resource_block, _split_ai_delete);
}

bool scenario_set_active_ai_resource(long scenario_index, scenario_ai_resource_type type)
{
	bool success = false;

	if (IN_RANGE(type, 0, k_number_of_scenario_ai_types - 1) && scenario_has_split_ai_resources(scenario_index))
	{
		struct scenario *scenario = (struct scenario *)tag_get(SCENARIO_GROUP_TAG, scenario_index);
		scenario_resources_definition *resources = TAG_BLOCK_GET_ELEMENT(&scenario->scenario_resources, 0, scenario_resources_definition);

		if (type < resources->ai_resources.count)
		{
			tag_reference *reference = TAG_BLOCK_GET_ELEMENT(&resources->ai_resources, type, tag_reference);

			if (resolve_tag_reference(reference))
			{
				success = scenario_update_split_ai(scenario_index, reference->index, _split_ai_load);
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
				success = scenario_update_split_ai(scenario_index, ai_resource_index, _split_ai_save);

				if (success)
				{
					struct scenario *scenario = (struct scenario *)tag_get(SCENARIO_GROUP_TAG, scenario_index);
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
		struct scenario *scenario = (struct scenario *)tag_get(SCENARIO_GROUP_TAG, scenario_index);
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
			struct scenario *scenario = (struct scenario *)tag_get(SCENARIO_GROUP_TAG, scenario_index);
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
						scenario_update_split_ai(scenario_index, ai_resource_index, _split_ai_load);
					}
					else
					{
						scenario_update_split_ai(scenario_index, ai_resource_index, _split_ai_adjust_indexes);
						scenario_update_split_ai(scenario_index, ai_resource_index, _split_ai_append);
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

	return true;
}

/* ---------- scenario resources */

static scenario_resource_private_definition *get_resource_definition(long type)
{
	return IN_RANGE(type, 0, NUMBER_OF_SCENARIO_RESOURCE_TYPES - 1) ? scenario_resource_private_definitions[type] : NULL;
}

static bool sort_resource_field(void const *element0, void const *element1, void const *data)
{
	scenario_resource_field_definition const *field0 = (scenario_resource_field_definition const *)element0;
	scenario_resource_field_definition const *field1 = (scenario_resource_field_definition const *)element1;

	return field0->type == field1->type ? field0->order > field1->order : field0->type > field1->type;
}

static bool match_object_names(void const *element0, void const *element1)
{
	return csstrnicmp((char const *)element0, (char const *)element1, 32) == 0;
}

static long find_or_create_resource_tag(long tag_index, unsigned long group_tag, char const *name)
{
	if (tag_index == NONE)
	{
		tag_index = tag_loaded(group_tag, name);

		if (tag_index == NONE)
		{
			tag_index = tag_new(group_tag, name);

			match_assert(THIS_FILE, 1817, tag_index!=NONE);
		}
	}

	return tag_index;
}

static bool scenario_resource_type_writeable(long scenario_index, long type, bool *block_in_resource)
{
	bool writeable = true;
	struct scenario *scenario = (struct scenario *)tag_get(SCENARIO_GROUP_TAG, scenario_index);

	*block_in_resource = false;

	if (scenario->scenario_resources.count)
	{
		scenario_resources_definition *resources = TAG_BLOCK_GET_ELEMENT(&scenario->scenario_resources, 0, scenario_resources_definition);

		if (IN_RANGE(type, 0, resources->references.count - 1))
		{
			tag_reference *reference = TAG_BLOCK_GET_ELEMENT(&resources->references, type, tag_reference);

			writeable = !tag_file_read_only(reference->group_tag, reference->name);
			*block_in_resource = true;
		}
	}

	return writeable;
}

static bool block_definition_has_block_definition_recursive(tag_block_definition const *block_definition, tag_block_definition const *definition)
{
	bool found = block_definition == definition;

	if (!found)
	{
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
	}

	return found;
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
			if (TEST_MASK(FLAG(resource_field->type), FLAG(_scenario_resource_block_share) | FLAG(_scenario_resource_block_replace))
				&& block_definition_has_block_definition_recursive((tag_block_definition const *)resource_field->definition, definition))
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

bool scenario_block_writeable(long scenario_index, tag_block_definition const *definition, bool *block_in_resource)
{
	bool writeable = true;
	long type = scenario_resource_type_from_block_definition(definition);

	match_assert(THIS_FILE, 1950, block_in_resource);

	*block_in_resource = false;

	if (type != NONE)
	{
		writeable = scenario_resource_type_writeable(scenario_index, type, block_in_resource);
	}
	else if (scenario_has_split_ai_resources(scenario_index))
	{
		tag_group *ai_resource_group = tag_group_get(SCENARIO_AI_RESOURCE_TAG);

		if (block_definition_has_block_definition_recursive(ai_resource_group->header_block_definition, definition))
		{
			writeable = scenario_active_ai_resource_editable(scenario_index);
			*block_in_resource = true;
		}
	}

	return writeable;
}

void scenario_resources_initialize(void)
{
	long type;

	for (type = 0; type < NUMBER_OF_SCENARIO_RESOURCE_TYPES; type++)
	{
		scenario_resource_private_definition *definition = get_resource_definition(type);
		scenario_resource_field_definition *fields = definition->fields;
		long field_index;

		for (field_index = 0; fields[field_index].type != _scenario_resource_field_terminator; field_index++)
		{
		}

		qsort_elements(fields, field_index, sizeof(scenario_resource_field_definition), sort_resource_field, NULL);

		for (field_index = 0; fields[field_index].type < _scenario_resource_block_master_by_index; field_index++)
		{
		}

		master_block_start[type] = &definition->fields[field_index];
	}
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

/* ---------- saving of the resources */

void scenario_resource_save_begin(scenario_resources_definition *resources, bool create_references)
{
	long count;
	long type;

	if (create_references)
	{
		tag_block_resize(&resources->references, NUMBER_OF_SCENARIO_RESOURCE_TYPES);
	}

	count = resources->references.count;

	for (type = 0; type < count; type++)
	{
		tag_reference *reference = TAG_BLOCK_GET_ELEMENT(&resources->references, type, tag_reference);

		reference->index = NONE;
	}
}

/* The scenario keeps the elements that it shared with the resource, the resource is loaded again from its file. */
static void scenario_resource_release_shared_blocks(long type, long resource_index)
{
	if (resource_index != NONE)
	{
		scenario_resource_private_definition const *definition = get_resource_definition(type);
		void *resource = tag_get(definition->group_tag, resource_index);
		bool released = false;
		scenario_resource_field_definition const *fields = definition->fields;
		long field_index;

		for (field_index = 0; fields[field_index].type != _scenario_resource_field_terminator; field_index++)
		{
			scenario_resource_field_definition const *resource_field = &fields[field_index];

			if (resource_field->type == _scenario_resource_block_share)
			{
				tag_block_initialize((tag_block *)((byte *)resource + resource_field->resource_offset), (tag_block_definition *)resource_field->definition);
				released = true;
			}
		}

		if (released)
		{
			tag_reload(tag_get_group_tag(resource_index), tag_get_name(resource_index));
		}
	}
}

bool scenario_resource_save(long scenario_index, char const *name, scenario_resources_definition *resources, scenario_resource_type type, bool check_read_only)
{
	bool success = false;
	scenario_resource_private_definition const *definition;
	tag_reference *reference;
	char temp_resource_path[k_maximum_filename_length];

	match_assert(THIS_FILE, 2336, IN_RANGE(type, 0, NUMBER_OF_SCENARIO_RESOURCE_TYPES-1));

	definition = get_resource_definition(type);
	reference = TAG_BLOCK_GET_ELEMENT(&resources->references, type, tag_reference);

	if (!name)
	{
		name = temp_resource_path;
		csstrnzcpy(temp_resource_path, reference->name, sizeof(temp_resource_path));
	}
	else
	{
		tag_reference_set(reference, reference->group_tag, name);
	}

	if (!check_read_only || !tag_file_read_only(reference->group_tag, name))
	{
		long resource_index = find_or_create_resource_tag(reference->index, definition->group_tag, name);
		struct scenario *scenario = (struct scenario *)tag_get(SCENARIO_GROUP_TAG, scenario_index);
		void *resource = tag_get(definition->group_tag, resource_index);
		scenario_resource_field_definition const *fields = definition->fields;
		long previous_resource_type_check = 0;
		long field_index;

		for (field_index = 0; fields[field_index].type != _scenario_resource_field_terminator; field_index++)
		{
			scenario_resource_field_definition const *resource_field = &fields[field_index];
			void *source;
			void *dest;

			match_assert(THIS_FILE, 2367, resource_field->type>=previous_resource_type_check);
			previous_resource_type_check = resource_field->type;

			source = (byte *)scenario + resource_field->scenario_offset;
			dest = (byte *)resource + resource_field->resource_offset;

			switch (resource_field->type)
			{
				case _scenario_resource_block_replace:
				{
					tag_block *source_block = (tag_block *)source;
					tag_block *dest_block = (tag_block *)dest;

					match_assert(THIS_FILE, 2379, source_block->definition==resource_field->definition);
					match_assert(THIS_FILE, 2382, dest_block->definition==resource_field->definition);

					tag_block_delete_all_elements(dest_block);
					duplicate_recursive_tag_block_elements(source_block, dest_block);
					break;
				}
				case _scenario_resource_block_share:
				{
					tag_block *source_block = (tag_block *)source;
					tag_block *dest_block = (tag_block *)dest;

					match_assert(THIS_FILE, 2393, source_block->definition==resource_field->definition);
					match_assert(THIS_FILE, 2396, dest_block->definition==resource_field->definition);

					tag_block_delete_all_elements(dest_block);
					*dest_block = *source_block;
					break;
				}
				case _scenario_resource_data_replace:
				{
					tag_data *source_data = (tag_data *)source;
					tag_data *dest_data = (tag_data *)dest;
					tag_field temp_field;

					match_assert(THIS_FILE, 2407, source_data->definition==resource_field->definition);
					match_assert(THIS_FILE, 2410, dest_data->definition==resource_field->definition);

					temp_field.name = "";
					temp_field.type = _field_data;
					temp_field.definition = source_data->definition;
					tag_field_copy(&temp_field, dest_data, source_data);
					break;
				}
				case _scenario_resource_block_append:
				case _scenario_resource_block_master_by_index:
				{
					tag_block *source_block = (tag_block *)source;
					tag_block *dest_block = (tag_block *)dest;

					match_assert(THIS_FILE, 2426, source_block->definition==resource_field->definition);
					match_assert(THIS_FILE, 2429, dest_block->definition==resource_field->definition);

					tag_block_delete_all_elements(dest_block);

					/* only copy the elements that the resource uses */
					{
						array_template<unsigned long> element_bit_vector;
						long element_index;

						element_bit_vector.resize(BIT_VECTOR_SIZE_IN_LONGS(source_block->count));
						element_bit_vector.bit_vector_clear();

						{
							recursive_field_iterator field_iter(resource_index);

							field_iter.add_scan_type(_field_long_block_flags);
							field_iter.add_scan_type(_field_word_block_flags);
							field_iter.add_scan_type(_field_byte_block_flags);
							field_iter.add_scan_type(_field_char_block_index);
							field_iter.add_scan_type(_field_char_block_index_custom_search);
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
									switch (tag_field_get_base_type(field))
									{
										case _tag_field_type_block_index:
										case _tag_field_type_custom_block_index:
										{
											long block_index = tag_field_get_block_index(field, address);

											if (IN_RANGE(block_index, 0, source_block->count - 1))
											{
												element_bit_vector.bit_vector_set_flag(block_index, true);
											}
											else
											{
												tag_field_set_block_index(field, address, NONE);
											}
											break;
										}
										case _tag_field_type_flags:
										{
											unsigned long flags = tag_field_get_flags(field, address);

											match_assert(THIS_FILE, 2483, source_block->count<=LONG_BITS);

											bit_vector_or(source_block->count, &flags, element_bit_vector.get_elements(), element_bit_vector.get_elements());
											break;
										}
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

						match_assert(THIS_FILE, 2514, old_to_new_block_index_map.count==source_block->count);

						tag_block_indexes_adjust(resource_index, dest_block, old_to_new_block_index_map.get_elements(), source_block->count);
					}
					break;
				}
				case _scenario_resource_long_replace:
				{
					csmemcpy(dest, source, sizeof(long));
					break;
				}
				default:
				{
					match_vwarn(THIS_FILE, 2529, false, NULL);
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
	long count = resources->references.count;
	long type;

	for (type = 0; type < count; type++)
	{
		tag_reference *reference = TAG_BLOCK_GET_ELEMENT(&resources->references, type, tag_reference);

		if (reference->index != NONE)
		{
			if (save)
			{
				tag_save(reference->index);
			}

			scenario_resource_release_shared_blocks(type, reference->index);
			tag_reference_set(reference, tag_get_group_tag(reference->index), tag_get_name(reference->index));
		}
	}

	return false;
}

/* ---------- loading of the resources */

static bool scenario_resource_load(long scenario_index, scenario_resources_definition const *resources, scenario_resource_type type)
{
	match_assert(THIS_FILE, 2599, IN_RANGE(type, 0, NUMBER_OF_SCENARIO_RESOURCE_TYPES-1));

	bool success = false;

	if (IN_RANGE(type, 0, resources->references.count - 1))
	{
		scenario_resource_private_definition const *definition = get_resource_definition(type);
		tag_reference *resource_reference = TAG_BLOCK_GET_ELEMENT(&resources->references, type, tag_reference);

		if (resource_reference->index != NONE)
		{
			long resource_index = get_loadable_tag_index(resource_reference->index);
			struct scenario *scenario = (struct scenario *)tag_get(SCENARIO_GROUP_TAG, scenario_index);
			void *resource = tag_get(definition->group_tag, resource_index);
			scenario_resource_field_definition const *fields = definition->fields;
			long previous_resource_type_check;
			long field_index;

			/* the indexes have to be right before the blocks with references to them are copied */
			previous_resource_type_check = 0;

			for (field_index = 0; fields[field_index].type != _scenario_resource_field_terminator; field_index++)
			{
				scenario_resource_field_definition const *resource_field = &fields[field_index];

				match_assert(THIS_FILE, 2629, resource_field->type>=previous_resource_type_check);
				previous_resource_type_check = resource_field->type;

				scenario_resource_field_adjust_indexes(scenario, resource_field, resource_index, resource);
			}

			previous_resource_type_check = 0;

			for (field_index = 0; fields[field_index].type != _scenario_resource_field_terminator; field_index++)
			{
				scenario_resource_field_definition const *resource_field = &fields[field_index];
				void *source;
				void *dest;

				match_assert(THIS_FILE, 2645, resource_field->type>=previous_resource_type_check);
				previous_resource_type_check = resource_field->type;

				source = (byte *)resource + resource_field->resource_offset;
				dest = (byte *)scenario + resource_field->scenario_offset;

				switch (resource_field->type)
				{
					case _scenario_resource_block_share:
					case _scenario_resource_block_replace:
					{
						tag_block *source_block = (tag_block *)source;
						tag_block *dest_block = (tag_block *)dest;

						match_assert(THIS_FILE, 2658, source_block->definition==resource_field->definition);
						match_assert(THIS_FILE, 2661, dest_block->definition==resource_field->definition);

						tag_block_delete_all_elements(dest_block);
						duplicate_recursive_tag_block_elements(source_block, dest_block);
						break;
					}
					case _scenario_resource_data_replace:
					{
						tag_data *source_data = (tag_data *)source;
						tag_data *dest_data = (tag_data *)dest;
						tag_field temp_field;

						match_assert(THIS_FILE, 2672, source_data->definition==resource_field->definition);
						match_assert(THIS_FILE, 2675, dest_data->definition==resource_field->definition);

						temp_field.name = "";
						temp_field.type = _field_data;
						temp_field.definition = source_data->definition;
						tag_field_copy(&temp_field, dest_data, source_data);

						if (dest_data->definition->copy_data)
						{
							dest_data->definition->copy_data(scenario, dest_data->address, dest_data->address, dest_data->size, 0);
						}
						break;
					}
					case _scenario_resource_block_append:
					{
						tag_block *source_block = (tag_block *)source;
						tag_block *dest_block = (tag_block *)dest;

						match_assert(THIS_FILE, 2698, source_block->definition==resource_field->definition);
						match_assert(THIS_FILE, 2701, dest_block->definition==resource_field->definition);

						duplicate_recursive_tag_block_elements(source_block, dest_block);
						break;
					}
					case _scenario_resource_block_master_by_index:
					{
						break;
					}
					case _scenario_resource_long_replace:
					{
						csmemcpy(dest, source, sizeof(long));
						break;
					}
					default:
					{
						match_vwarn(THIS_FILE, 2716, false, NULL);
						break;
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

/* What the resources hold is not kept in the scenario itself. */
void scenario_delete_data_in_resources(struct scenario *scenario)
{
	if (scenario_has_split_scenario_resources(scenario))
	{
		scenario_resources_definition *resources = TAG_BLOCK_GET_ELEMENT(&scenario->scenario_resources, 0, scenario_resources_definition);
		long count = resources->references.count;
		long type;

		for (type = 0; type < count; type++)
		{
			tag_reference *reference = TAG_BLOCK_GET_ELEMENT(&resources->references, type, tag_reference);

			if (tag_file_exists(reference->group_tag, reference->name))
			{
				scenario_resource_field_definition const *fields = get_resource_definition(type)->fields;
				long field_index;

				for (field_index = 0; fields[field_index].type != _scenario_resource_field_terminator; field_index++)
				{
					scenario_resource_field_definition const *resource_field = &fields[field_index];
					void *address = (byte *)scenario + resource_field->scenario_offset;

					switch (resource_field->type)
					{
						case _scenario_resource_block_share:
						case _scenario_resource_block_replace:
						{
							tag_block_delete_all_elements((tag_block *)address);
							break;
						}
						case _scenario_resource_data_replace:
						{
							tag_data_resize((tag_data *)address, 0);
							break;
						}
						case _scenario_resource_long_replace:
						{
							*(long *)address = 0;
							break;
						}
					}
				}
			}
		}
	}

	if (scenario_has_split_hs_source(scenario))
	{
		tag_block_delete_all_elements(&scenario->hs_source_files);
	}

	if (scenario_has_split_ai_resources(scenario))
	{
		scenario_delete_split_ai(scenario);
	}
}

bool scenario_load_scenario_resources_for_editing(long scenario_index)
{
	bool success = true;

	if (scenario_has_split_scenario_resources(scenario_index))
	{
		struct scenario *scenario = (struct scenario *)tag_get(SCENARIO_GROUP_TAG, scenario_index);
		scenario_resources_definition *resources = TAG_BLOCK_GET_ELEMENT(&scenario->scenario_resources, 0, scenario_resources_definition);
		long count;
		long type;

		scenario_delete_data_in_resources(scenario);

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

static void mark_used_editor_folder(tag_field const *field, void *address, tag_block *referenced_block, long tag_index, void *context)
{
	c_static_flags<k_maximum_scenario_editor_folders> *unused_folders = (c_static_flags<k_maximum_scenario_editor_folders> *)context;

	match_assert(THIS_FILE, 2242, context);

	switch (tag_field_get_base_type(field))
	{
		case _tag_field_type_block_index:
		case _tag_field_type_custom_block_index:
		{
			long folder_index = tag_field_get_block_index(field, address);

			if (IN_RANGE(folder_index, 0, k_maximum_scenario_editor_folders - 1))
			{
				unused_folders->set(folder_index, false);
			}
			break;
		}
	}
}

bool scenario_merge_scenario_resources(long scenario_index)
{
	bool success = true;

	if (scenario_has_split_scenario_resources(scenario_index))
	{
		struct scenario *scenario = (struct scenario *)tag_get(SCENARIO_GROUP_TAG, scenario_index);
		scenario_resources_definition *resources = TAG_BLOCK_GET_ELEMENT(&scenario->scenario_resources, 0, scenario_resources_definition);
		c_static_flags<k_maximum_scenario_object_names> stale_object_names;
		c_static_flags<k_maximum_scenario_object_names> stale_environment_objects;
		c_static_flags<k_maximum_scenario_editor_folders> stale_editor_folders;
		long type;

		stale_object_names.set_all();
		stale_environment_objects.set_all();
		stale_editor_folders.set_all();

		/* the blocks that the resources append to only keep what the blocks without a resource use */
		for (type = 0; type < NUMBER_OF_SCENARIO_RESOURCE_TYPES; type++)
		{
			if (type >= resources->references.count || TAG_BLOCK_GET_ELEMENT(&resources->references, type, tag_reference)->index == NONE)
			{
				scenario_resource_field_definition const *fields = get_resource_definition(type)->fields;
				long field_index;

				for (field_index = 0; fields[field_index].type != _scenario_resource_field_terminator; field_index++)
				{
					scenario_resource_field_definition const *resource_field = &fields[field_index];

					switch (resource_field->type)
					{
					case _scenario_resource_block_replace:
						{
							tag_block *block = (tag_block *)((byte *)scenario + resource_field->scenario_offset);
							long count;
							long element_index;

							for (element_index = 0, count = block->count; element_index < count; element_index++)
							{
								c_tag_field_scanner field_scanner(block->definition->current_field_set->field_ptr, tag_block_get_element(block, element_index));

								field_scanner.add_scan_type(_field_char_block_index);
								field_scanner.add_scan_type(_field_short_block_index);
								field_scanner.add_scan_type(_field_long_block_index);

								while (field_scanner.next())
								{
									tag_field const *field = field_scanner.field();
									void const *address = field_scanner.address();
									void const *definition = field->definition;
									long block_index = tag_field_get_block_index(field, address);

									if (definition == scenario->object_names.definition)
									{
										if (IN_RANGE(block_index, 0, scenario->object_names.count - 1))
										{
											stale_object_names.set(block_index, false);
										}
									}
									else if (definition == scenario->environment_objects.definition)
									{
										if (IN_RANGE(block_index, 0, scenario->environment_objects.count - 1))
										{
											stale_environment_objects.set(block_index, false);
										}
									}
								}
							}
							break;
						}
					}
				}
			}
		}

		tag_block_references_iterate(scenario_index, &scenario->editor_folders, mark_used_editor_folder, &stale_editor_folders);
		tag_block_delete_elements_and_adjust_indexes(scenario_index, &scenario->object_names, stale_object_names.get_bits_direct());
		tag_block_delete_elements_and_adjust_indexes(scenario_index, &scenario->environment_objects, stale_environment_objects.get_bits_direct());
		tag_block_delete_elements_and_adjust_indexes(scenario_index, &scenario->editor_folders, stale_editor_folders.get_bits_direct());

		for (type = 0; type < resources->references.count; type++)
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

/* ---------- cluster data */

bool scenario_cluster_data_is_out_of_date(long scenario_index, long cluster_data_index)
{
	c_tag_group_dependencies_untracked suppress_scenario_dependency;
	bool out_of_date = false;
	struct scenario *scenario = (struct scenario *)tag_get(SCENARIO_GROUP_TAG, scenario_index);
	scenario_structure_bsp_reference *bsp_reference = TAG_BLOCK_GET_ELEMENT(&scenario->structure_bsp_references, cluster_data_index, scenario_structure_bsp_reference);
	long structure_bsp_index = tag_loaded(bsp_reference->structure_bsp.group_tag, bsp_reference->structure_bsp.name);

	if (structure_bsp_index != NONE)
	{
		structure_bsp *structure = (structure_bsp *)tag_get(STRUCTURE_BSP_TAG, structure_bsp_index);
		s_scenario_cluster_data *cluster_data = TAG_BLOCK_GET_ELEMENT(&scenario->cluster_data, cluster_data_index, s_scenario_cluster_data);

		out_of_date = cluster_data->structure_bsp_checksum != structure->import_info_checksum
			|| cluster_data->cluster_centroids.count != structure->clusters.count;
	}

	return out_of_date;
}

void scenario_update_cluster_data(long scenario_index, long cluster_data_index)
{
	struct scenario *scenario = (struct scenario *)tag_get(SCENARIO_GROUP_TAG, scenario_index);
	scenario_structure_bsp_reference *bsp_reference = TAG_BLOCK_GET_ELEMENT(&scenario->structure_bsp_references, cluster_data_index, scenario_structure_bsp_reference);

	if (bsp_reference->structure_bsp.index != NONE)
	{
		structure_bsp *structure = (structure_bsp *)tag_get(STRUCTURE_BSP_TAG, bsp_reference->structure_bsp.index);
		s_scenario_cluster_data *cluster_data = TAG_BLOCK_GET_ELEMENT(&scenario->cluster_data, cluster_data_index, s_scenario_cluster_data);

		if (scenario_cluster_data_is_out_of_date(scenario_index, cluster_data_index))
		{
			long cluster_count = structure->clusters.count;
			long cluster_index;

			cluster_data->structure_bsp_checksum = structure->import_info_checksum;
			tag_block_resize(&cluster_data->cluster_centroids, cluster_count);
			tag_block_resize(&cluster_data->background_sounds, cluster_count);
			tag_block_resize(&cluster_data->sound_environments, cluster_count);
			tag_block_resize(&cluster_data->weather_properties, cluster_count);
			tag_block_resize(&cluster_data->atmospheric_fog_properties, cluster_count);

			for (cluster_index = 0; cluster_index < structure->clusters.count; cluster_index++)
			{
				structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, cluster_index, structure_cluster);
				s_scenario_cluster_property *background_sound = TAG_BLOCK_GET_ELEMENT(&cluster_data->background_sounds, cluster_index, s_scenario_cluster_property);
				s_scenario_cluster_property *sound_environment = TAG_BLOCK_GET_ELEMENT(&cluster_data->sound_environments, cluster_index, s_scenario_cluster_property);
				s_scenario_cluster_property *weather = TAG_BLOCK_GET_ELEMENT(&cluster_data->weather_properties, cluster_index, s_scenario_cluster_property);
				s_scenario_cluster_property *atmospheric_fog = TAG_BLOCK_GET_ELEMENT(&cluster_data->atmospheric_fog_properties, cluster_index, s_scenario_cluster_property);
				real_point3d *centroid = TAG_BLOCK_GET_ELEMENT(&cluster_data->cluster_centroids, cluster_index, real_point3d);

				background_sound->type = cluster->background_sound_palette_index;
				sound_environment->type = cluster->sound_environment_palette_index;
				weather->type = cluster->weather_palette_index;
				atmospheric_fog->type = cluster->scenario_atmospheric_fog_index;
				centroid->x = (cluster->bounds.x0 + cluster->bounds.x1) * 0.5f;
				centroid->y = (cluster->bounds.y0 + cluster->bounds.y1) * 0.5f;
				centroid->z = (cluster->bounds.z0 + cluster->bounds.z1) * 0.5f;
			}
		}
	}
}

/* ---------- script files */

char *hs_source_file_get_directory(s_file_reference const *file, char *directory)
{
	return file_reference_get_name(file, FLAG(_name_directory_bit), directory);
}

static int __cdecl alphabetize_file_references(void const *element0, void const *element1)
{
	char n1[k_maximum_filename_length];
	char n2[k_maximum_filename_length];

	file_reference_get_name((s_file_reference const *)element0, FLAG(_name_filename_bit), n1);
	file_reference_get_name((s_file_reference const *)element1, FLAG(_name_filename_bit), n2);

	return csstricmp(n1, n2);
}

bool scenario_add_hs_source(long scenario_index, char const *name)
{
	bool success = false;
	struct scenario *scenario = (struct scenario *)tag_get(SCENARIO_GROUP_TAG, scenario_index);
	tag_block *script_sources;

	if (scenario->scenario_resources.count)
	{
		script_sources = &TAG_BLOCK_GET_ELEMENT(&scenario->scenario_resources, 0, scenario_resources_definition)->script_sources;

		if (script_sources->count >= 1)
		{
			s_file_reference script_file;
			char script_file_path[k_maximum_filename_length];
			char data_script_directory[k_maximum_filename_length];
			char scenario_script_directory[k_maximum_filename_length];

			file_reference_create_from_path(&script_file, name, false);
			hs_source_file_get_directory(&script_file, script_file_path);
			hs_scenario_get_script_directories(tag_get_name(scenario_index), data_script_directory, sizeof(data_script_directory), scenario_script_directory, sizeof(scenario_script_directory));

			if (csstricmp(data_script_directory, script_file_path) == 0)
			{
				char script_file_path_and_name[k_maximum_filename_length];
				char local_script_file_name[k_maximum_filename_length];
				long count;
				long index;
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
					long new_index = tag_block_insert_element(script_sources, index);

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
	struct scenario *scenario = (struct scenario *)tag_get(SCENARIO_GROUP_TAG, scenario_index);
	char name[k_maximum_filename_length];
	char tag_directory[k_maximum_filename_length];
	s_file_reference scripts_directory;
	s_file_reference globals_directory;

	hs_scenario_get_script_directories(tag_get_name(scenario_index), name, sizeof(name), tag_directory, sizeof(tag_directory));
	file_reference_create_from_path(&scripts_directory, name, true);
	file_reference_create_from_path(&globals_directory, "data\\globals", true);

	if (!scenario_has_split_hs_source(scenario_index))
	{
		tag_block *source_files = &scenario->hs_source_files;
		s_file_reference files[k_maximum_hs_source_files_per_scenario];
		long file_count;
		short file_index;

		tag_block_delete_all_elements(source_files);

		file_reference_create_from_path(&files[0], "data\\globals\\global_scripts.hsc", false);
		file_count = (short)find_files(0, &scripts_directory, k_maximum_hs_source_files_per_scenario - 1, &files[1]);
		qsort(&files[1], file_count, sizeof(s_file_reference), alphabetize_file_references);

		for (file_index = 0; file_index < file_count + 1; file_index++)
		{
			s_file_reference *file = &files[file_index];

			file_reference_get_name(file, FLAG(_name_extension_bit), name);

			if (csstricmp(name, "hsc") == 0)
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

						if (file_index != 0)
						{
							tag_block_delete_element(source_files, source_index);
						}
						else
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
		struct scenario *scenario = (struct scenario *)tag_get(SCENARIO_GROUP_TAG, scenario_index);

		if (scenario_resource_make_valid_for_scenario(scenario_index))
		{
			tag_block *script_sources = &TAG_BLOCK_GET_ELEMENT(&scenario->scenario_resources, 0, scenario_resources_definition)->script_sources;

			if (!script_sources->count)
			{
				char data_script_directory[k_maximum_filename_length];
				char tag_script_directory[k_maximum_filename_length];
				long count;
				long source_index;

				tag_block_resize(script_sources, scenario->hs_source_files.count);
				count = script_sources->count;

				hs_scenario_get_script_directories(tag_get_name(scenario_index), data_script_directory, sizeof(data_script_directory), tag_script_directory, sizeof(tag_script_directory));

				for (source_index = 0; source_index < count; source_index++)
				{
					tag_reference *reference = TAG_BLOCK_GET_ELEMENT(script_sources, source_index, tag_reference);
					hs_source_file *source_file = TAG_BLOCK_GET_ELEMENT(&scenario->hs_source_files, source_index, hs_source_file);
					char script_path[k_maximum_filename_length];

					if (source_index == 0)
					{
						csstrnzcpy(script_path, "globals\\global_scripts", sizeof(script_path));
					}
					else
					{
						csstrnzcpy(script_path, tag_script_directory, sizeof(script_path));
						csstrnzcat(script_path, "\\", sizeof(script_path));
						csstrnzcat(script_path, source_file->name, sizeof(script_path));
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

/* The ai resources get the names that belong to the name of the scenario. */
void scenario_rename_ai_resources(long scenario_index)
{
	if (scenario_has_split_ai_resources(scenario_index))
	{
		struct scenario *scenario = (struct scenario *)tag_get(SCENARIO_GROUP_TAG, scenario_index);
		tag_block *ai_resources = &TAG_BLOCK_GET_ELEMENT(&scenario->scenario_resources, 0, scenario_resources_definition)->ai_resources;
		long index;

		for (index = 0; index < MIN(k_number_of_scenario_ai_types, ai_resources->count); index++)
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
		}
	}
}

#endif // TAG_BUILD
