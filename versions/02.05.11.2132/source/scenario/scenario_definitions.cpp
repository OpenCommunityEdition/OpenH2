/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai_orders.h"
#include "ai/ai_scenario_definitions.h"
#include "ai/cs_scenario_definitions.h"
#include "ai/sector.h"
#include "ai/squads.h"
#include "ai/styles.h"
#include "ai/zone.h"
#include "cache/predicted_resources.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "cutscene/cinematics_definitions.h"
#include "cutscene/recorded_animation_definitions.h"
#include "editor/editor_stubs.h"
#include "game/game_time.h"
#include "hs/hs.h"
#include "hs/hs_scenario_definitions.h"
#include "math/periodic_functions.h"
#include "math/real_math.h"
#include "objects/object_placement.h"
#include "objects/object_scenario_definitions.h"
#include "objects/object_types.h"
#include "scenario/scenario.h"
#include "scenario/scenario_definitions.h"
#include "scenario/scenario_object_definitions.h"
#include "scenario/scenario_resource_definitions.h"
#include "structures/detail_object_definitions.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structure_physics_definitions.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\scenario\\scenario_definitions.cpp"

enum
{
	NUMBER_OF_SCENARIO_GAME_TYPES = 15,
	NUMBER_OF_SCENARIO_TYPES = 3,
	NUMBER_OF_SCENARIO_FLAGS = 2,
	NUMBER_OF_CUTSCENE_TITLE_JUSTIFICATIONS = 3
};

/* ---------- types */

/* The first version of the scenario, with room for blocks to come. */
struct scenario_v1
{
	tag_reference unused_references[3];
	tag_block sky_references;
	short type;
	word flags;
	tag_block scenario_references;
	real local_north;
	long unused0[39];
	tag_block predicted_ui_resources;
	tag_block functions;
	tag_data editor_scenario_data;
	tag_block comments;
	tag_block environment_objects;
	long unused1[53];
	tag_block object_names;
	tag_block scenery;
	tag_block scenery_palette;
	tag_block bipeds;
	tag_block biped_palette;
	tag_block vehicles;
	tag_block vehicle_palette;
	tag_block equipment;
	tag_block equipment_palette;
	tag_block weapons;
	tag_block weapon_palette;
	tag_block device_groups;
	tag_block machines;
	tag_block machine_palette;
	tag_block controls;
	tag_block control_palette;
	tag_block light_fixtures;
	tag_block light_fixture_palette;
	tag_block sound_scenery;
	tag_block sound_scenery_palette;
	tag_block lights;
	tag_block lights_palette;
	long unused2[15];
	tag_block starting_profiles;
	tag_block players;
	tag_block trigger_volumes;
	tag_block recorded_animations;
	tag_block netgame_flags;
	tag_block netgame_equipment;
	tag_block starting_equipment;
	tag_block bsp_switch_trigger_volumes;
	tag_block decals;
	tag_block decal_palette;
	tag_block detail_object_collection_palette;
	long unused3[9];
	tag_block ai_style_palette;
	tag_block ai_squad_groups;
	tag_block ai_squads;
	tag_block ai_zones;
	tag_block ai_actor_palette;
	tag_block ai_character_palette;
	tag_block ai_pathfinding_data;
	tag_block ai_animation_references;
	tag_block ai_script_references;
	tag_block ai_recording_references;
	tag_block ai_conversations;
	tag_data hs_syntax_data;
	tag_data hs_string_constants;
	tag_block hs_scripts;
	tag_block hs_globals;
	tag_block hs_references;
	tag_block hs_source_files;
	tag_block cs_script_data;
	long unused4[3];
	tag_block cutscene_flags;
	tag_block cutscene_camera_points;
	tag_block cutscene_chapter_titles;
	long unused5[27];
	tag_reference custom_object_names;
	tag_reference chapter_title_text;
	tag_reference hud_messages;
	tag_block structure_bsp_references;
};

struct scenario_structure_bsp_reference_v1
{
	long unused[4];
	tag_reference structure_bsp;
};

/* ---------- prototypes */

bool trigger_volume_postprocess(long tag_index, void *element, bool for_editing);
bool cutscene_title_postprocess(long tag_index, void *element, bool for_editing);
bool load_old_scenario_structure_bsp_reference(unsigned long version, tag_field const *old_fields, long old_count, long old_size, void *old_address, tag_field const *new_fields, long new_count, long new_size, void *new_address);
bool load_old_scenario(unsigned long version, tag_field const *old_fields, long old_count, long old_size, void *old_address, tag_field const *new_fields, long new_count, long new_size, void *new_address);
static char *format_netgame_flags(long tag_index, tag_block *block, long element_index, char *string);
static char *format_netgame_equipment(long tag_index, tag_block *block, long element_index, char *string);
static bool scenario_environment_object_postprocess(long tag_index, scenario_environment_object *environment_object, bool for_editing);
static bool scenario_environment_object_custom_search_matches_definition(tag_field const *block_index_field, tag_block_definition const *block_definition);
static tag_block *scenario_environment_object_custom_search_object_block(long tag_index, tag_field const *block_index_field, void const *block_index_reference, void const *parent_element_address);
static bool scenario_postprocess(long tag_index, bool for_editing);

static void scenario_build_bsp_switch_triggers(long tag_index, bool for_editing);
static bool scenario_block_can_be_merged(tag_block *block);
static void merge_scenario(long tag_index, scenario *scenario);
static void merge_scenario_resources(long tag_index);
static void update_scenario_cluster_data(long tag_index);
static void fixup_scenario_datums(scenario *scenario);
static s_scenario_object *find_scenario_object_from_environment_object(scenario *scenario, scenario_environment_object const *environment_object);
static void resolve_environment_object_references(long tag_index, scenario *scenario);

/* ---------- globals */

TAG_ENUM(scenario_function_bounds_mode_enum_definition, NUMBER_OF_SCENARIO_FUNCTION_BOUNDS_MODES)
{
	"clip",
	"clip and normalize",
	"scale to fit"
};

TAG_FLAGS(scenario_function_flags_definition, NUMBER_OF_SCENARIO_FUNCTION_FLAGS)
{
	"scripted#the level script will set this value; the other settings here will be ignored.",
	"invert#result of function is one minus actual result",
	"additive",
	"always active#function does not deactivate when at or below lower bound"
};

TAG_BLOCK(scenario_function_block, MAXIMUM_FUNCTIONS_PER_SCENARIO, sizeof(scenario_function), NULL, NULL, NULL)
{
	{ _field_long_flags, "flags", &scenario_function_flags_definition },
	{ _field_string, "name^" },
	{ _field_real, "period:seconds#this is the period for the above function (lower values make the function oscillate quickly, higher values make it oscillate slowly)" },
	{ _field_short_block_index, "scale period by#multiply this function by the above period", &scenario_function_block },
	{ _field_enum, "function", &global_periodic_functions_enum },
	{ _field_short_block_index, "scale function by#multiply this function by the result of the above function", &scenario_function_block },
	{ _field_enum, "wobble function#the curve used for the wobble", &global_periodic_functions_enum },
	{ _field_real, "wobble period:seconds#the length of time it takes for the magnitude of this function to complete a wobble" },
	{ _field_real, "wobble magnitude:percent#the amount of random wobble in the magnitude" },
	{ _field_real_fraction, "square wave threshold#if non-zero, all values above the square wave threshold are snapped to 1.0, and all values below it are snapped to 0.0 to create a square wave." },
	{ _field_short_integer, "step count#the number of discrete values to snap to (e.g., a step count of 5 would snap the function to 0.00,0.25,0.50,0.75 or 1.00)" },
	{ _field_enum, "map to", &global_transition_functions_enum },
	{ _field_short_integer, "sawtooth count#the number of times this function should repeat (e.g., a sawtooth count of 5 would give the function a value of 1.0 at each of 0.25,0.50,0.75 as well as at 1.0" },
	FIELD_PAD(2),
	{ _field_short_block_index, "scale result by#multiply this function (from a weapon, vehicle, etc.) final result of all of the above math", &scenario_function_block },
	{ _field_enum, "bounds mode#controls how the bounds, below, are used", &scenario_function_bounds_mode_enum_definition },
	{ _field_real_fraction_bounds, "bounds" },
	FIELD_PAD(4),
	FIELD_PAD(2),
	{ _field_short_block_index, "turn off with#if the specified function is off, so is this function", &scenario_function_block },
	FIELD_PAD(16),
	FIELD_PAD(16),
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(scenario_object_names_block, MAXIMUM_OBJECT_NAMES_PER_SCENARIO, sizeof(scenario_object_name), NULL, NULL, NULL)
{
	{ _field_string, "name^" },
	FIELD_PAD(4),
	FIELD_TERMINATOR
};

TAG_ENUM(scenario_game_type_enum_definition, NUMBER_OF_SCENARIO_GAME_TYPES)
{
	"none",
	"ctf",
	"slayer",
	"oddball",
	"king of the hill",
	"race",
	"terminator",
	"stub",
	"ignored1",
	"ignored2",
	"ignored3",
	"ignored4",
	"all games",
	"all except ctf",
	"all except race & ctf"
};

static TAG_REFERENCE_DEFINITION(global_item_collection_reference, 'itmc');

TAG_ENUM(netgame_flag_type_enum_definition, NUMBER_OF_NETGAME_FLAG_TYPES)
{
	"ctf - flag",
	"ctf - vehicle",
	"oddball - ball spawn",
	"race - track",
	"race - vehicle",
	"vegas - bank",
	"teleport from",
	"teleport to",
	"hill - flag"
};

TAG_FLAGS(netgame_equipment_flags_definition, NUMBER_OF_NETGAME_EQUIPMENT_FLAGS)
{
	"levitate"
};

TAG_BLOCK(scenario_netgame_equipment_block, MAXIMUM_SCENARIO_NETGAME_EQUIPMENT_PER_SCENARIO, sizeof(scenario_netgame_equipment), NULL, format_netgame_equipment, NULL)
{
	{ _field_long_flags, "flags", &netgame_equipment_flags_definition },
	{ _field_enum, "type 0", &scenario_game_type_enum_definition },
	{ _field_enum, "type 1", &scenario_game_type_enum_definition },
	{ _field_enum, "type 2", &scenario_game_type_enum_definition },
	{ _field_enum, "type 3", &scenario_game_type_enum_definition },
	{ _field_short_integer, "team index" },
	{ _field_short_integer, "spawn time (in seconds, 0 = default)" },
	FIELD_PAD(48),
	{ _field_real_point3d, "position" },
	{ _field_angle, "facing:degress" },
	{ _field_tag_reference, "item collection", &global_item_collection_reference },
	FIELD_PAD(48),
	FIELD_TERMINATOR
};

TAG_FLAGS(starting_equipment_flags_definition, NUMBER_OF_NETGAME_STARTING_EQUIPMENT_FLAGS)
{
	"no grenades",
	"plasma grenades"
};

TAG_BLOCK(scenario_starting_equipment_block, MAXIMUM_SCENARIO_STARTING_EQUIPMDNG_PER_SCENARIO, sizeof(scenario_starting_equipment), NULL, NULL, NULL)
{
	{ _field_long_flags, "flags", &starting_equipment_flags_definition },
	{ _field_enum, "type 0", &scenario_game_type_enum_definition },
	{ _field_enum, "type 1", &scenario_game_type_enum_definition },
	{ _field_enum, "type 2", &scenario_game_type_enum_definition },
	{ _field_enum, "type 3", &scenario_game_type_enum_definition },
	FIELD_PAD(48),
	{ _field_tag_reference, "item collection 1", &global_item_collection_reference },
	{ _field_tag_reference, "item collection 2", &global_item_collection_reference },
	{ _field_tag_reference, "item collection 3", &global_item_collection_reference },
	{ _field_tag_reference, "item collection 4", &global_item_collection_reference },
	{ _field_tag_reference, "item collection 5", &global_item_collection_reference },
	{ _field_tag_reference, "item collection 6", &global_item_collection_reference },
	FIELD_PAD(48),
	FIELD_TERMINATOR
};

TAG_BLOCK(scenario_netgame_flags_block, MAXIMUM_SCENARIO_NETGAME_FLAGS_PER_SCENARIO, sizeof(scenario_netgame_flag), NULL, format_netgame_flags, NULL)
{
	{ _field_real_point3d, "position" },
	{ _field_angle, "facing:degress" },
	{ _field_enum, "type", &netgame_flag_type_enum_definition },
	{ _field_short_integer, "team index" },
	{ _field_tag_reference, "weapon group", &global_item_collection_reference },
	FIELD_PAD(112),
	FIELD_TERMINATOR
};

static TAG_REFERENCE_DEFINITION(starting_profile_weapon_reference, WEAPON_DEFINITION_TAG);

TAG_BLOCK(scenario_profiles_block, MAXIMUM_SCENARIO_PLAYERS_PER_BLOCK, sizeof(scenario_starting_profile), NULL, NULL, NULL)
{
	{ _field_string, "name^" },
	{ _field_real_fraction, "starting health modifier:[0,1]" },
	{ _field_real_fraction, "starting shield modifier:[0,1]" },
	{ _field_tag_reference, "primary weapon", &starting_profile_weapon_reference },
	{ _field_short_integer, "rounds loaded" },
	{ _field_short_integer, "rounds total" },
	{ _field_tag_reference, "secondary weapon", &starting_profile_weapon_reference },
	{ _field_short_integer, "rounds loaded" },
	{ _field_short_integer, "rounds total" },
	{ _field_char_integer, "starting fragmentation grenade count" },
	{ _field_char_integer, "starting plasma grenade count" },
	{ _field_char_integer, "starting <unknown> grenade count" },
	{ _field_char_integer, "starting <unknown> grenade count" },
	FIELD_PAD(20),
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(scenario_players_block, MAXIMUM_SCENARIO_PLAYERS_PER_BLOCK, sizeof(scenario_player), NULL, NULL, NULL)
{
	{ _field_real_point3d, "position" },
	{ _field_angle, "facing:degrees" },
	{ _field_short_integer, "team index" },
	{ _field_short_integer, "bsp index" },
	{ _field_enum, "type 0", &scenario_game_type_enum_definition },
	{ _field_enum, "type 1", &scenario_game_type_enum_definition },
	{ _field_enum, "type 2", &scenario_game_type_enum_definition },
	{ _field_enum, "type 3", &scenario_game_type_enum_definition },
	FIELD_PAD(24),
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(scenario_trigger_volume_block, MAXIMUM_TRIGGER_VOLUMES_PER_SCENARIO, sizeof(scenario_trigger_volume), trigger_volume_postprocess, NULL, NULL)
{
	{ _field_short_integer, "" },
	FIELD_PAD(2),
	{ _field_string, "name^" },
	{ _field_array_start, "", (void *)15 },
	{ _field_real, "" },
	FIELD_ARRAY_END,
	FIELD_TERMINATOR
};

TAG_BLOCK(scenario_bsp_switch_trigger_volume_block, MAXIMUM_TRIGGER_VOLUMES_PER_SCENARIO, sizeof(scenario_bsp_switch_trigger_volume), NULL, NULL, NULL)
{
	{ _field_short_block_index, "trigger volume", &scenario_trigger_volume_block },
	{ _field_short_integer, "source" },
	{ _field_short_integer, "destination" },
	FIELD_PAD(2),
	FIELD_TERMINATOR
};

static TAG_REFERENCE_DEFINITION(scenario_decal_reference, DECAL_DEFINITION_TAG);

GLOBAL_TAG_BLOCK(scenario_decal_palette_block, MAXIMUM_DECAL_PALETTES_PER_SCENARIO, sizeof(scenario_decal_palette_entry), NULL, NULL, NULL)
{
	{ _field_tag_reference, "reference^", &scenario_decal_reference },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(scenario_decals_block, MAXIMUM_DECALS_PER_SCENARIO, sizeof(scenario_decal), NULL, NULL, NULL)
{
	{ _field_short_block_index, "decal type^", &scenario_decal_palette_block },
	{ _field_char_integer, "yaw[-127,127]*" },
	{ _field_char_integer, "pitch[-127,127]*" },
	{ _field_real_point3d, "position*" },
	FIELD_TERMINATOR
};

TAG_BLOCK(scenario_detail_object_collection_palette_block, MAXIMUM_DETAIL_OBJECT_LAYERS_PER_STRUCTURE, sizeof(scenario_detail_object_collection_palette_entry), NULL, NULL, NULL)
{
	{ _field_tag_reference, "name^", &global_detail_object_collection_reference },
	FIELD_PAD(32),
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(scenario_cutscene_flag_block, MAXIMUM_CUTSCENE_FLAGS_PER_SCENARIO, sizeof(scenario_cutscene_flag), NULL, NULL, NULL)
{
	FIELD_PAD(4),
	{ _field_string, "name^" },
	{ _field_real_point3d, "position" },
	{ _field_real_euler_angles2d, "facing" },
	FIELD_PAD(36),
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(scenario_cutscene_camera_point_block, MAXIMUM_CUTSCENE_CAMERA_POINTS_PER_SCENARIO, sizeof(scenario_cutscene_camera_point), NULL, NULL, NULL)
{
	{ _field_word_flags, "flags", &scenario_cutscene_camera_flags },
	{ _field_enum, "type", &scenario_cutscene_camera_types },
	{ _field_string, "name^" },
	FIELD_CUSTOM('cmed'),
	FIELD_PAD(4),
	{ _field_real_point3d, "position" },
	{ _field_real_euler_angles3d, "orientation" },
	{ _field_angle, "field of view" },
	FIELD_PAD(36),
	FIELD_TERMINATOR
};

TAG_ENUM(cutscene_title_style_enum_definition, 5)
{
	"plain",
	"bold",
	"italics",
	"condensed",
	"underlined"
};

TAG_ENUM(cutscene_title_justification_enum_definition, NUMBER_OF_CUTSCENE_TITLE_JUSTIFICATIONS)
{
	"left",
	"right",
	"center"
};

TAG_FLAGS(cutscene_title_flags_definition, 2)
{
	"wrap horizontally",
	"wrap vertically"
};

TAG_BLOCK(scenario_cutscene_title_block, MAXIMUM_CUTSCENE_TITLES_PER_SCENARIO, sizeof(scenario_cutscene_title), cutscene_title_postprocess, NULL, NULL)
{
	FIELD_PAD(4),
	{ _field_string, "name^" },
	FIELD_PAD(4),
	{ _field_rectangle2d, "text bounds (on screen)" },
	{ _field_short_integer, "string index" },
	FIELD_PAD(2),
	{ _field_enum, "justification", &cutscene_title_justification_enum_definition },
	FIELD_PAD(2),
	FIELD_PAD(4),
	{ _field_argb_color, "text color" },
	{ _field_argb_color, "shadow color" },
	{ _field_real, "fade in time [seconds]" },
	{ _field_real, "up time [seconds]" },
	{ _field_real, "fade out time [seconds]" },
	FIELD_PAD(16),
	FIELD_TERMINATOR
};

tag_reference_definition structure_bsp_reference_non_resolving = { FLAG(_tag_reference_non_resolving_bit), STRUCTURE_BSP_TAG, NULL };

tag_reference_definition structure_lightmap_reference_non_resolving = { FLAG(_tag_reference_non_resolving_bit), STRUCTURE_LIGHTMAP_TAG, NULL };

tag_field scenario_structure_bsp_reference_tags_v1[] =
{
	FIELD_PAD(16),
	{ _field_tag_reference, "structure bsp^", &structure_bsp_reference_non_resolving },
	FIELD_TERMINATOR
};

tag_field scenario_structure_bsp_reference_tags_v2[] =
{
	FIELD_PAD(16),
	{ _field_tag_reference, "structure bsp^", &structure_bsp_reference_non_resolving },
	{ _field_tag_reference, "structure lightmap^", &structure_lightmap_reference_non_resolving },
	FIELD_EXPLANATION("lightmap options", 
		"The following fields control the behavior of the lightmapper\n"
		"\n"
		"GLOBAL DIFFUSE REFLECTION: controlls how much surfaces reflect light. ranges from 0.0 to 1.0.  A value of 0.0 defaults to 0.6f\n"
		"\n"
		"RADIANCE ESTIMATE SEARCH DISTANCE: how far the code will look for photons. bigger levels need a bigger search radius.  Measured, in world units, 0.0 defaults to 1.0\n"
		"\n"
		"LUMINELS PER WORLD UNIT: how many lightmap pixels there should be per world unit.  0.0 defaults to 3.0"),
	{ _field_real, "global diffuse reflection" },
	{ _field_real, "radiance est. search distance" },
	FIELD_PAD(4),
	{ _field_real, "luminels per world unit" },
	FIELD_PAD(16),
	FIELD_TERMINATOR
};

static tag_field_set scenario_structure_bsp_reference_field_sets[] =
{
	TAG_FIELD_SET(scenario_structure_bsp_reference_tags_v1, 0, load_old_scenario_structure_bsp_reference, sizeof(scenario_structure_bsp_reference_v1)),
	TAG_FIELD_SET(scenario_structure_bsp_reference_tags_v2, 0, NULL, sizeof(scenario_structure_bsp_reference))
};

TAG_BLOCK_WITH_FIELD_SETS(scenario_structure_bsp_reference_block, "scenario_structure_bsp_reference_block", MAXIMUM_STRUCTURE_BSPS_PER_SCENARIO, scenario_structure_bsp_reference_field_sets, NULL, NULL, NULL, NULL);

static TAG_REFERENCE_DEFINITION(child_scenario_reference, SCENARIO_GROUP_TAG);

TAG_BLOCK(scenario_child_scenario_block, MAXIMUM_CHILD_SCENARIOS_PER_SCENARIO, sizeof(scenario_child_scenario_reference), NULL, NULL, NULL)
{
	{ _field_tag_reference, "child scenario", &child_scenario_reference },
	FIELD_PAD(16),
	FIELD_TERMINATOR
};

static TAG_REFERENCE_DEFINITION(scenario_sky_reference_definition, SKY_DEFINITION_TAG);

TAG_BLOCK(scenario_sky_reference_block, MAXIMUM_SKIES_PER_SCENARIO, sizeof(scenario_sky_reference), NULL, NULL, NULL)
{
	{ _field_tag_reference, "sky", &scenario_sky_reference_definition },
	FIELD_TERMINATOR
};

static TAG_REFERENCE_DEFINITION(scenario_game_globals_reference, GAME_GLOBALS_DEFINITION_TAG);
static TAG_REFERENCE_DEFINITION(scenario_hud_message_text_reference, 'hmt ');

static TAG_REFERENCE_DEFINITION(scenario_unicode_string_list_reference, 'ustr');

static TAG_DATA_DEFINITION(editor_scenario_data_definition, FLAG(_tag_data_not_in_cache_file_bit), 0, MAXIMUM_EDITOR_SCENARIO_DATA_SIZE, NULL, NULL);

static TAG_DATA_DEFINITION(editor_comment_data_definition, FLAG(_tag_data_is_text_bit) | FLAG(_tag_data_not_in_cache_file_bit), 0, MAXIMUM_EDITOR_COMMENT_LENGTH, NULL, NULL);

TAG_BLOCK(editor_comment_block, MAXIMUM_EDITOR_COMMENTS, sizeof(scenario_comment), NULL, NULL, NULL)
{
	{ _field_real_point3d, "position" },
	FIELD_PAD(16),
	{ _field_data, "comment", &editor_comment_data_definition },
	FIELD_TERMINATOR
};

static s_block_index_custom_search_definition scenario_environment_object_search = { scenario_environment_object_custom_search_object_block, scenario_environment_object_custom_search_matches_definition };

GLOBAL_TAG_BLOCK(scenario_environment_object_block, MAXIMUM_ENVIRONMENT_OBJECTS_PER_SCENARIO, sizeof(scenario_environment_object), scenario_environment_object_postprocess, NULL, NULL)
{
	FIELD_CUSTOM('envf'),
	{ _field_short_block_index, "bsp*", &scenario_structure_bsp_reference_block },
	{ _field_short_integer, "" },
	{ _field_long_integer, "unique id*" },
	FIELD_PAD(4),
	{ _field_tag, "object definition tag*" },
	{ _field_long_block_index_custom_search, "object*^", &scenario_environment_object_search },
	FIELD_PAD(44),
	FIELD_TERMINATOR
};

TAG_ENUM(scenario_type_enum_definition, NUMBER_OF_SCENARIO_TYPES)
{
	"solo",
	"multiplayer",
	"main menu"
};

TAG_FLAGS(scenario_flags_definition, NUMBER_OF_SCENARIO_FLAGS)
{
	"cortana hack#sort cortana in front of other transparent geometry",
	"always draw sky#always draw sky 0, even if no +sky polygons are visible"
};

TAG_BLOCK(syntax_datum_block, k_maximum_hs_syntax_nodes_per_scenario, sizeof(hs_syntax_node), NULL, NULL, NULL)
{
	{ _field_short_integer, "datum header" },
	{ _field_short_integer, "script index/function index/constant type union" },
	{ _field_short_integer, "type" },
	{ _field_short_integer, "flags" },
	{ _field_long_integer, "next node index" },
	{ _field_long_integer, "data" },
	{ _field_long_integer, "source_offset" },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(scenario_cluster_background_sounds_block, MAXIMUM_CLUSTERS_PER_STRUCTURE, sizeof(scenario_cluster_background_sound), NULL, NULL, NULL)
{
	{ _field_short_block_index, "type^", &structure_bsp_background_sound_palette_block },
	FIELD_PAD(2),
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(scenario_cluster_sound_environments_block, MAXIMUM_CLUSTERS_PER_STRUCTURE, sizeof(scenario_cluster_sound_environment), NULL, NULL, NULL)
{
	{ _field_short_block_index, "type^", &structure_bsp_sound_environment_palette_block },
	FIELD_PAD(2),
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(scenario_cluster_points_block, MAXIMUM_CLUSTERS_PER_STRUCTURE, sizeof(scenario_cluster_point), NULL, NULL, NULL)
{
	{ _field_real_point3d, "centroid*" },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(scenario_cluster_data_block, MAXIMUM_STRUCTURE_BSPS_PER_SCENARIO, sizeof(scenario_cluster_data), NULL, NULL, NULL)
{
	{ _field_tag_reference, "bsp*", &structure_bsp_reference_non_resolving },
	{ _field_block, "background sounds*", &scenario_cluster_background_sounds_block },
	{ _field_block, "sound environments*", &scenario_cluster_sound_environments_block },
	{ _field_long_integer, "bsp checksum*" },
	{ _field_block, "cluster centroids*", &scenario_cluster_points_block },
	FIELD_TERMINATOR
};

tag_field scenario_tags_v1[] =
{
	{ _field_tag_reference, "DON'T USE", &structure_bsp_reference_non_resolving },
	{ _field_tag_reference, "WON'T USE", &structure_bsp_reference_non_resolving },
	{ _field_tag_reference, "CAN'T USE#set me!! me!!!  i do something cool!!!  you'll be happy forever if there this tag reference is filled in!  don't believe the lies!!! LIESSSS!!!!!!!!  YESS, MY PRECIOUSSSSS, LIESSSS...", &scenario_sky_reference_definition },
	{ _field_block, "skies", &scenario_sky_reference_block },
	{ _field_enum, "type", &scenario_type_enum_definition },
	{ _field_word_flags, "flags", &scenario_flags_definition },
	{ _field_block, "@child scenarios", &scenario_child_scenario_block },
	{ _field_angle, "local north" },
	FIELD_PAD(20),
	FIELD_PAD(136),
	{ _field_block, "predicted resources*", &predicted_resource_block },
	{ _field_block, "functions", &scenario_function_block },
	{ _field_data, "editor scenario data", &editor_scenario_data_definition },
	{ _field_block, "comments", &editor_comment_block },
	{ _field_block, "environment objects", &scenario_environment_object_block },
	FIELD_PAD(212),
	{ _field_block, "object names*", &scenario_object_names_block },
	{ _field_block, "scenery", &scenario_scenery_block },
	{ _field_block, "scenery palette", &scenario_scenery_palette_block },
	{ _field_block, "bipeds", &scenario_biped_block },
	{ _field_block, "biped palette", &scenario_biped_palette_block },
	{ _field_block, "vehicles", &scenario_vehicle_block },
	{ _field_block, "vehicle palette", &scenario_vehicle_palette_block },
	{ _field_block, "equipment", &scenario_equipment_block },
	{ _field_block, "equipment palette", &scenario_equipment_palette_block },
	{ _field_block, "weapons", &scenario_weapon_block },
	{ _field_block, "weapon palette", &scenario_weapon_palette_block },
	{ _field_block, "device groups", &device_group_block },
	{ _field_block, "machines", &scenario_machine_block },
	{ _field_block, "machine palette", &scenario_machine_palette_block },
	{ _field_block, "controls", &scenario_control_block },
	{ _field_block, "control palette", &scenario_control_palette_block },
	{ _field_block, "light fixtures", &scenario_light_fixture_block },
	{ _field_block, "light fixtures palette", &scenario_light_fixture_palette_block },
	{ _field_block, "sound scenery", &scenario_sound_scenery_block },
	{ _field_block, "sound scenery palette", &scenario_sound_scenery_palette_block },
	{ _field_block, "light volumes", &scenario_light_block },
	{ _field_block, "light volumes palette", &scenario_light_palette_block },
	FIELD_PAD(60),
	{ _field_block, "player starting profile", &scenario_profiles_block },
	{ _field_block, "player starting locations", &scenario_players_block },
	{ _field_block, "trigger volumes", &scenario_trigger_volume_block },
	{ _field_block, "recorded animations", &recorded_animation_block },
	{ _field_block, "netgame flags", &scenario_netgame_flags_block },
	{ _field_block, "netgame equipment", &scenario_netgame_equipment_block },
	{ _field_block, "starting equipment", &scenario_starting_equipment_block },
	{ _field_block, "bsp switch trigger volumes", &scenario_bsp_switch_trigger_volume_block },
	{ _field_block, "decals", &scenario_decals_block },
	{ _field_block, "decal palette", &scenario_decal_palette_block },
	{ _field_block, "detail object collection palette", &scenario_detail_object_collection_palette_block },
	FIELD_PAD(36),
	{ _field_block, "style pallette", &style_palette_block },
	{ _field_block, "squad groups", &squad_groups_block },
	{ _field_block, "squads", &squads_block },
	{ _field_block, "zones", &zone_block },
	{ _field_block, "actor palette", &actor_palette_block },
	{ _field_block, "character palette", &character_palette_block },
	{ _field_block, "ai pathfinding data", &pathfinding_data_block },
	{ _field_block, "ai animation references", &ai_animation_reference_block },
	{ _field_block, "ai script references", &ai_script_reference_block },
	{ _field_block, "ai recording references", &ai_recording_reference_block },
	{ _field_block, "ai conversations", &ai_conversation_block },
	{ _field_data, "script syntax data", &hs_old_syntax_data_definition },
	{ _field_data, "script string data", &hs_string_data_definition },
	{ _field_block, "scripts*", &hs_scripts_block },
	{ _field_block, "globals*", &hs_globals_block },
	{ _field_block, "references*", &hs_references_block },
	{ _field_block, "source files*", &hs_source_files_block },
	{ _field_block, "scripting data", &cs_script_data_block },
	FIELD_PAD(12),
	{ _field_block, "cutscene flags", &scenario_cutscene_flag_block },
	{ _field_block, "cutscene camera points", &scenario_cutscene_camera_point_block },
	{ _field_block, "cutscene titles", &scenario_cutscene_title_block },
	FIELD_PAD(108),
	{ _field_tag_reference, "custom object names", &scenario_unicode_string_list_reference },
	{ _field_tag_reference, "ingame help text", &scenario_unicode_string_list_reference },
	{ _field_tag_reference, "hud messages", &scenario_hud_message_text_reference },
	{ _field_block, "structure bsps", &scenario_structure_bsp_reference_block },
	FIELD_TERMINATOR
};

tag_field scenario_tags_v2[] =
{
	{ _field_tag_reference, "DON'T USE", &structure_bsp_reference_non_resolving },
	{ _field_block, "skies", &scenario_sky_reference_block },
	{ _field_enum, "type", &scenario_type_enum_definition },
	{ _field_word_flags, "flags", &scenario_flags_definition },
	{ _field_block, "@child scenarios", &scenario_child_scenario_block },
	{ _field_angle, "local north" },
	{ _field_block, "predicted resources*", &predicted_resource_block },
	{ _field_block, "functions", &scenario_function_block },
	{ _field_data, "editor scenario data", &editor_scenario_data_definition },
	{ _field_block, "comments", &editor_comment_block },
	{ _field_block, "environment objects", &scenario_environment_object_block },
	{ _field_block, "object names*", &scenario_object_names_block },
	{ _field_block, "scenery", &scenario_scenery_block },
	{ _field_block, "scenery palette", &scenario_scenery_palette_block },
	{ _field_block, "bipeds", &scenario_biped_block },
	{ _field_block, "biped palette", &scenario_biped_palette_block },
	{ _field_block, "vehicles", &scenario_vehicle_block },
	{ _field_block, "vehicle palette", &scenario_vehicle_palette_block },
	{ _field_block, "equipment", &scenario_equipment_block },
	{ _field_block, "equipment palette", &scenario_equipment_palette_block },
	{ _field_block, "weapons", &scenario_weapon_block },
	{ _field_block, "weapon palette", &scenario_weapon_palette_block },
	{ _field_block, "device groups", &device_group_block },
	{ _field_block, "machines", &scenario_machine_block },
	{ _field_block, "machine palette", &scenario_machine_palette_block },
	{ _field_block, "controls", &scenario_control_block },
	{ _field_block, "control palette", &scenario_control_palette_block },
	{ _field_block, "light fixtures", &scenario_light_fixture_block },
	{ _field_block, "light fixtures palette", &scenario_light_fixture_palette_block },
	{ _field_block, "sound scenery", &scenario_sound_scenery_block },
	{ _field_block, "sound scenery palette", &scenario_sound_scenery_palette_block },
	{ _field_block, "light volumes", &scenario_light_block },
	{ _field_block, "light volumes palette", &scenario_light_palette_block },
	{ _field_block, "player starting profile", &scenario_profiles_block },
	{ _field_block, "player starting locations", &scenario_players_block },
	{ _field_block, "trigger volumes", &scenario_trigger_volume_block },
	{ _field_block, "recorded animations", &recorded_animation_block },
	{ _field_block, "netgame flags", &scenario_netgame_flags_block },
	{ _field_block, "netgame equipment", &scenario_netgame_equipment_block },
	{ _field_block, "starting equipment", &scenario_starting_equipment_block },
	{ _field_block, "bsp switch trigger volumes", &scenario_bsp_switch_trigger_volume_block },
	{ _field_block, "decals", &scenario_decals_block },
	{ _field_block, "decal palette", &scenario_decal_palette_block },
	{ _field_block, "detail object collection palette", &scenario_detail_object_collection_palette_block },
	{ _field_block, "style pallette", &style_palette_block },
	{ _field_block, "squad groups", &squad_groups_block },
	{ _field_block, "squads", &squads_block },
	{ _field_block, "zones", &zone_block },
	{ _field_block, "actor palette", &actor_palette_block },
	{ _field_block, "character palette", &character_palette_block },
	{ _field_block, "ai pathfinding data", &pathfinding_data_block },
	{ _field_block, "ai animation references", &ai_animation_reference_block },
	{ _field_block, "ai script references", &ai_script_reference_block },
	{ _field_block, "ai recording references", &ai_recording_reference_block },
	{ _field_block, "ai conversations", &ai_conversation_block },
	{ _field_data, "script syntax data", &hs_old_syntax_data_definition },
	{ _field_data, "script string data", &hs_string_data_definition },
	{ _field_block, "scripts*", &hs_scripts_block },
	{ _field_block, "globals*", &hs_globals_block },
	{ _field_block, "references*", &hs_references_block },
	{ _field_block, "source files*", &hs_source_files_block },
	{ _field_block, "scripting data", &cs_script_data_block },
	{ _field_block, "cutscene flags", &scenario_cutscene_flag_block },
	{ _field_block, "cutscene camera points", &scenario_cutscene_camera_point_block },
	{ _field_block, "cutscene titles", &scenario_cutscene_title_block },
	{ _field_tag_reference, "custom object names", &scenario_unicode_string_list_reference },
	{ _field_tag_reference, "ingame help text", &scenario_unicode_string_list_reference },
	{ _field_tag_reference, "hud messages", &scenario_hud_message_text_reference },
	{ _field_block, "structure bsps", &scenario_structure_bsp_reference_block },
	{ _field_block, "scenario resources", &scenario_resources_block },
	{ _field_block, "structure physics", &global_structure_physics_block },
	FIELD_PAD(24),
	{ _field_block, "hs syntax datums", &syntax_datum_block },
	{ _field_block, "Orders", &orders_block },
	{ _field_block, "Triggers", &triggers_block },
	{ _field_block, "background sound palette", &structure_bsp_background_sound_palette_block },
	{ _field_block, "sound environment palette", &structure_bsp_sound_environment_palette_block },
	FIELD_PAD(72),
	{ _field_block, "scenario cluster data", &scenario_cluster_data_block },
	FIELD_TERMINATOR
};

static tag_field_set scenario_field_sets[] =
{
	TAG_FIELD_SET(scenario_tags_v1, 0, load_old_scenario, sizeof(scenario_v1)),
	TAG_FIELD_SET(scenario_tags_v2, 0, NULL, sizeof(scenario))
};

static TAG_BLOCK_WITH_FIELD_SETS(scenario_block, "scenario", 1, scenario_field_sets, NULL, NULL, NULL, NULL);

TAG_GROUP_WITH_BLOCK(scenario, SCENARIO_GROUP_TAG, 2, FLAG(_tag_group_is_game_critical_bit) | FLAG(_tag_group_is_part_of_scenario_bit), NONE, scenario_postprocess, scenario_block);

/* The blocks that a scenario keeps for itself when it takes over another one. */
static tag_block_definition *unmerged_scenario_blocks[] =
{
	&scenario_players_block,
	&scenario_child_scenario_block,
	&scenario_structure_bsp_reference_block,
	&scenario_sky_reference_block,
	&scenario_detail_object_collection_palette_block,
	&hs_scripts_block,
	&hs_globals_block,
	&hs_references_block,
	&hs_source_files_block
};

/* ---------- code */

bool trigger_volume_postprocess(long tag_index, void *element, bool for_editing)
{
	scenario_trigger_volume *trigger_volume = (scenario_trigger_volume *)element;

	if (trigger_volume->type != _trigger_volume_type_bounding_box
		&& magnitude_squared3d(&trigger_volume->bounding_box.forward) > 0.f
		&& magnitude_squared3d(&trigger_volume->bounding_box.up) > 0.f)
	{
		static bool reported = false;

		if (!reported)
		{
			reported = true;
			error(_error_silent, "fixing some trigger volumes including '%s'", trigger_volume->name);
		}

		trigger_volume->type = _trigger_volume_type_bounding_box;
	}

	return true;
}

bool cutscene_title_postprocess(long tag_index, void *element, bool for_editing)
{
	scenario_cutscene_title *title = (scenario_cutscene_title *)element;

	if (!for_editing && !game_in_editor())
	{
		title->fade_in_time *= TICKS_PER_SECOND;
		title->fade_out_time *= TICKS_PER_SECOND;
		title->up_time = title->up_time * TICKS_PER_SECOND + title->fade_in_time;
	}

	return true;
}

bool load_old_scenario_structure_bsp_reference(unsigned long version, tag_field const *old_fields, long old_count, long old_size, void *old_address, tag_field const *new_fields, long new_count, long new_size, void *new_address)
{
	scenario_structure_bsp_reference_v1 *old_references = (scenario_structure_bsp_reference_v1 *)old_address;
	scenario_structure_bsp_reference *new_references = (scenario_structure_bsp_reference *)new_address;
	long index;

	match_assert(THIS_FILE, 633, old_count==new_count);

	if (version != 0)
	{
		match_assert(THIS_FILE, 638, 0);
		return false;
	}

	if (old_size != sizeof(scenario_structure_bsp_reference_v1))
	{
		match_assert(THIS_FILE, 645, 0);
		return false;
	}

	if (new_size != sizeof(scenario_structure_bsp_reference))
	{
		match_assert(THIS_FILE, 652, 0);
		return false;
	}

	for (index = 0; index < new_count; index++)
	{
		reassign_tag_reference_and_memory(&new_references[index].structure_bsp, &old_references[index].structure_bsp);
	}

	return true;
}

bool load_old_scenario(unsigned long version, tag_field const *old_fields, long old_count, long old_size, void *old_address, tag_field const *new_fields, long new_count, long new_size, void *new_address)
{
	scenario_v1 *old_scenario = (scenario_v1 *)old_address;
	scenario *new_scenario = (scenario *)new_address;

	match_assert(THIS_FILE, 1218, old_count==new_count);
	match_assert(THIS_FILE, 1219, old_count==1);

	if (version != 0)
	{
		match_assert(THIS_FILE, 1224, 0);
		return false;
	}

	if (old_size != sizeof(scenario_v1))
	{
		match_assert(THIS_FILE, 1231, 0);
		return false;
	}

	if (new_size != sizeof(scenario))
	{
		match_assert(THIS_FILE, 1238, 0);
		return false;
	}

	if (old_scenario->unused_references[1].name)
	{
		match_free(THIS_FILE, 1247, old_scenario->unused_references[1].name);
	}

	if (old_scenario->unused_references[2].name)
	{
		match_free(THIS_FILE, 1248, old_scenario->unused_references[2].name);
	}

#define COPY_BLOCK(name) csmemcpy(&new_scenario->name, &old_scenario->name, sizeof(new_scenario->name))

	reassign_tag_reference_and_memory(&new_scenario->old_structure_bsp_reference, &old_scenario->unused_references[0]);
	COPY_BLOCK(sky_references);
	new_scenario->type = old_scenario->type;
	new_scenario->flags = old_scenario->flags;
	COPY_BLOCK(scenario_references);
	new_scenario->local_north = old_scenario->local_north;
	COPY_BLOCK(predicted_ui_resources);
	COPY_BLOCK(functions);
	reassign_tag_data_and_memory(&new_scenario->editor_scenario_data, &old_scenario->editor_scenario_data);
	COPY_BLOCK(comments);
	COPY_BLOCK(environment_objects);
	COPY_BLOCK(object_names);
	COPY_BLOCK(scenery);
	COPY_BLOCK(scenery_palette);
	COPY_BLOCK(bipeds);
	COPY_BLOCK(biped_palette);
	COPY_BLOCK(vehicles);
	COPY_BLOCK(vehicle_palette);
	COPY_BLOCK(equipment);
	COPY_BLOCK(equipment_palette);
	COPY_BLOCK(weapons);
	COPY_BLOCK(weapon_palette);
	COPY_BLOCK(device_groups);
	COPY_BLOCK(machines);
	COPY_BLOCK(machine_palette);
	COPY_BLOCK(controls);
	COPY_BLOCK(control_palette);
	COPY_BLOCK(light_fixtures);
	COPY_BLOCK(light_fixture_palette);
	COPY_BLOCK(sound_scenery);
	COPY_BLOCK(sound_scenery_palette);
	COPY_BLOCK(lights);
	COPY_BLOCK(lights_palette);
	COPY_BLOCK(starting_profiles);
	COPY_BLOCK(players);
	COPY_BLOCK(trigger_volumes);
	COPY_BLOCK(recorded_animations);
	COPY_BLOCK(netgame_flags);
	COPY_BLOCK(netgame_equipment);
	COPY_BLOCK(starting_equipment);
	COPY_BLOCK(bsp_switch_trigger_volumes);
	COPY_BLOCK(decals);
	COPY_BLOCK(decal_palette);
	COPY_BLOCK(detail_object_collection_palette);
	COPY_BLOCK(ai_style_palette);
	COPY_BLOCK(ai_squad_groups);
	COPY_BLOCK(ai_squads);
	COPY_BLOCK(ai_zones);
	COPY_BLOCK(ai_animation_references);
	COPY_BLOCK(ai_script_references);
	COPY_BLOCK(ai_recording_references);
	COPY_BLOCK(ai_conversations);
	reassign_tag_data_and_memory(&new_scenario->hs_syntax_data, &old_scenario->hs_syntax_data);
	reassign_tag_data_and_memory(&new_scenario->hs_string_constants, &old_scenario->hs_string_constants);
	COPY_BLOCK(hs_scripts);
	COPY_BLOCK(hs_globals);
	COPY_BLOCK(hs_references);
	COPY_BLOCK(hs_source_files);
	COPY_BLOCK(cs_script_data);
	COPY_BLOCK(cutscene_flags);
	COPY_BLOCK(cutscene_camera_points);
	COPY_BLOCK(cutscene_chapter_titles);
	reassign_tag_reference_and_memory(&new_scenario->custom_object_names, &old_scenario->custom_object_names);
	reassign_tag_reference_and_memory(&new_scenario->chapter_title_text, &old_scenario->chapter_title_text);
	reassign_tag_reference_and_memory(&new_scenario->hud_messages, &old_scenario->hud_messages);
	COPY_BLOCK(structure_bsp_references);

#undef COPY_BLOCK

	return true;
}

static void scenario_build_bsp_switch_triggers(long tag_index, bool for_editing)
{
	scenario *scenario = scenario_get(tag_index);

	tag_block_resize(&scenario->bsp_switch_trigger_volumes, 0);

	if (!for_editing)
	{
		short trigger_volume_index;

		for (trigger_volume_index = 0; trigger_volume_index < scenario->trigger_volumes.count; trigger_volume_index++)
		{
			scenario_trigger_volume *trigger_volume = TAG_BLOCK_GET_ELEMENT(&scenario->trigger_volumes, trigger_volume_index, scenario_trigger_volume);
			char name[TAG_STRING_LENGTH + 1];
			char *separator;

			strcpy(name, trigger_volume->name);
			separator = strchr(name, ',');

			/* bsp<source>,<destination> */
			if (!strncmp(name, "bsp", strlen("bsp")) && separator)
			{
				short source_bsp_index;
				short destination_bsp_index;

				*separator = '\0';
				source_bsp_index = atoi(name + strlen("bsp"));
				destination_bsp_index = atoi(separator + 1);

				if (source_bsp_index != destination_bsp_index)
				{
					short element_index = (short)tag_block_add_element(&scenario->bsp_switch_trigger_volumes);
					scenario_bsp_switch_trigger_volume *switch_trigger_volume = TAG_BLOCK_GET_ELEMENT(&scenario->bsp_switch_trigger_volumes, element_index, scenario_bsp_switch_trigger_volume);
					struct scenario *old_global_scenario;
					short flag_index;

					switch_trigger_volume->trigger_volume_index = trigger_volume_index;
					switch_trigger_volume->source_bsp_index = source_bsp_index;
					switch_trigger_volume->destination_bsp_index = destination_bsp_index;
					switch_trigger_volume->safe_flag_index = NONE;

					old_global_scenario = global_scenario;
					global_scenario = scenario;

					for (flag_index = 0; flag_index < scenario->cutscene_flags.count; flag_index++)
					{
						scenario_cutscene_flag *flag = TAG_BLOCK_GET_ELEMENT(&scenario->cutscene_flags, flag_index, scenario_cutscene_flag);

						if (!csstricmp("safe", flag->name) && scenario_trigger_volume_test_point(trigger_volume_index, &flag->position))
						{
							switch_trigger_volume->safe_flag_index = flag_index;
							break;
						}
					}

					global_scenario = old_global_scenario;
				}
			}
		}
	}
}

static bool scenario_block_can_be_merged(tag_block *block)
{
	short index;

	for (index = 0; index < NUMBEROF(unmerged_scenario_blocks); index++)
	{
		if (block->definition == unmerged_scenario_blocks[index])
		{
			return false;
		}
	}

	return true;
}

static void merge_scenario(long tag_index, scenario *scenario)
{
	short reference_index;

	for (reference_index = 0; reference_index < scenario->scenario_references.count; reference_index++)
	{
		scenario_child_scenario_reference *reference = TAG_BLOCK_GET_ELEMENT(&scenario->scenario_references, reference_index, scenario_child_scenario_reference);
		long child_index = tag_loaded(reference->scenario.group_tag, reference->scenario.name);

		if (child_index != NONE)
		{
			struct scenario *child_scenario = scenario_get(child_index);
			tag_block *object_names = &scenario->object_names;
			short child_name_index;

			for (child_name_index = 0; child_name_index < child_scenario->object_names.count; child_name_index++)
			{
				scenario_object_name *child_name = TAG_BLOCK_GET_ELEMENT(&child_scenario->object_names, child_name_index, scenario_object_name);
				short name_index;

				for (name_index = 0; name_index < object_names->count; name_index++)
				{
					scenario_object_name *name = TAG_BLOCK_GET_ELEMENT(object_names, name_index, scenario_object_name);

					if (!csstricmp(name->name, child_name->name))
					{
						error(_error_silent, "AAAAAAAAAAAAAIIIIIIIIIIIIEEEEEEEEEEEEEEE!!!!!!!!!!!!!!!!");
						error(_error_silent, "object name '%s' exists in '%s' and '%s'... this will certainly fuck shit up", name->name, tag_name_strip_path(tag_get_name(tag_index)), tag_name_strip_path(tag_get_name(child_index)));
						break;
					}
				}
			}

			{
				tag_field_scan_state parent_scan_state;
				tag_field_scan_state child_scan_state;

				tag_field_scan_state_new(&parent_scan_state, tag_group_get(SCENARIO_GROUP_TAG)->header_block_definition->current_field_set->field_ptr, scenario);
				tag_field_scan_state_new(&child_scan_state, tag_group_get(SCENARIO_GROUP_TAG)->header_block_definition->current_field_set->field_ptr, child_scenario);
				tag_field_scan_state_add_field_type(&parent_scan_state, _field_block);
				tag_field_scan_state_add_field_type(&child_scan_state, _field_block);

				while (tag_field_scan(&parent_scan_state) && tag_field_scan(&child_scan_state))
				{
					tag_block *parent_block;
					tag_block *child_block;

					match_assert(THIS_FILE, 1581, parent_scan_state.field==child_scan_state.field);
					match_assert(THIS_FILE, 1582, parent_scan_state.field->type==_field_block);

					parent_block = (tag_block *)parent_scan_state.address;
					child_block = (tag_block *)child_scan_state.address;

					if (scenario_block_can_be_merged(child_block))
					{
						long *new_indexes = (long *)_alloca(child_block->count * sizeof(long));
						short element_index;

						for (element_index = 0; element_index < child_block->count; element_index++)
						{
							new_indexes[element_index] = parent_block->count + element_index;
						}

						tag_block_indexes_adjust(child_index, child_block, new_indexes, child_block->count);
					}
				}
			}

			{
				tag_field_scan_state parent_scan_state;
				tag_field_scan_state child_scan_state;

				tag_field_scan_state_new(&parent_scan_state, tag_group_get(SCENARIO_GROUP_TAG)->header_block_definition->current_field_set->field_ptr, scenario);
				tag_field_scan_state_new(&child_scan_state, tag_group_get(SCENARIO_GROUP_TAG)->header_block_definition->current_field_set->field_ptr, child_scenario);
				tag_field_scan_state_add_field_type(&parent_scan_state, _field_block);
				tag_field_scan_state_add_field_type(&child_scan_state, _field_block);

				while (tag_field_scan(&parent_scan_state) && tag_field_scan(&child_scan_state))
				{
					tag_block *parent_block;
					tag_block *child_block;

					match_assert(THIS_FILE, 1617, parent_scan_state.field==child_scan_state.field);
					match_assert(THIS_FILE, 1618, parent_scan_state.field->type==_field_block);

					parent_block = (tag_block *)parent_scan_state.address;
					child_block = (tag_block *)child_scan_state.address;

					if (scenario_block_can_be_merged(child_block))
					{
						short element_index;

						for (element_index = 0; element_index < child_block->count; element_index++)
						{
							long new_element_index = tag_block_add_element(parent_block);

							if (new_element_index != NONE)
							{
								duplicate_recursive_tag_block(child_block, element_index, parent_block, new_element_index);
							}
							else
							{
								match_vassert(THIS_FILE, 1637, 0, csprintf(temporary, "can't add any more items to scenario block '%s'", child_block->definition->name));
							}
						}
					}
				}
			}

			hs_scenario_merge(scenario, child_scenario);
			tag_unload(child_index);
		}
		else
		{
			error(_error_silent, "WARNING WARNING WARNING!!!! %s was included twice in the scenario. ARE YOU SURE YOU WANT TO DO THIS? (NO, YOU'RE NOT!!!)", reference->scenario.name);
		}
	}
}

static void merge_scenario_resources(long tag_index)
{
	scenario_merge_scenario_resources(tag_index);
	scenario_merge_hs_source(tag_index);
	scenario_merge_ai_resources(tag_index, game_in_editor());
}

static void update_scenario_cluster_data(long tag_index)
{
	scenario *scenario = scenario_get(tag_index);
	long structure_count = scenario->structure_bsp_references.count;
	tag_block *structure_references = &scenario->structure_bsp_references;
	tag_block *cluster_data_block;
	long cluster_remappings[MAXIMUM_STRUCTURE_BSPS_PER_SCENARIO];
	long structure_remappings[MAXIMUM_STRUCTURE_BSPS_PER_SCENARIO];
	long cluster_data_index;
	long structure_index;

	csmemset(cluster_remappings, NONE, sizeof(cluster_remappings));
	csmemset(structure_remappings, NONE, sizeof(structure_remappings));

	cluster_data_block = &scenario->cluster_data;

	for (cluster_data_index = 0; cluster_data_index < cluster_data_block->count; cluster_data_index++)
	{
		scenario_cluster_data *cluster_data = TAG_BLOCK_GET_ELEMENT(cluster_data_block, cluster_data_index, scenario_cluster_data);

		for (structure_index = 0; structure_index < structure_count; structure_index++)
		{
			scenario_structure_bsp_reference *structure_reference = TAG_BLOCK_GET_ELEMENT(structure_references, structure_index, scenario_structure_bsp_reference);

			if (tag_references_match(&cluster_data->structure_bsp, &structure_reference->structure_bsp))
			{
				if (structure_remappings[structure_index] == NONE)
				{
					cluster_remappings[cluster_data_index] = structure_index;
				}
				else
				{
					error(_error_silent, "cluster data %d and %d map to the same structure, defaulting to %d", cluster_data_index, structure_remappings[structure_index], structure_remappings[structure_index]);
				}
			}
		}
	}

	if (cluster_data_block->count < structure_count)
	{
		tag_block_resize(cluster_data_block, structure_count);
	}

	for (cluster_data_index = 0; cluster_data_index < structure_count; cluster_data_index++)
	{
		while (cluster_remappings[cluster_data_index] != NONE && cluster_remappings[cluster_data_index] != cluster_data_index)
		{
			long correct_cluster_data_index = cluster_remappings[cluster_data_index];

			match_assert(THIS_FILE, 1714, cluster_data_index>cluster_remappings[cluster_data_index]);
			match_assert(THIS_FILE, 1715, correct_cluster_data_index!=NONE);

			tag_block_swap_elements(cluster_data_block, cluster_data_index, correct_cluster_data_index);
		}

		if (cluster_remappings[cluster_data_index] == NONE)
		{
			scenario_cluster_data *cluster_data = TAG_BLOCK_GET_ELEMENT(cluster_data_block, cluster_data_index, scenario_cluster_data);
			scenario_structure_bsp_reference *structure_reference = TAG_BLOCK_GET_ELEMENT(structure_references, cluster_data_index, scenario_structure_bsp_reference);

			tag_reference_set(&cluster_data->structure_bsp, structure_reference->structure_bsp.group_tag, structure_reference->structure_bsp.name);
			tag_block_delete_all_elements(&cluster_data->background_sounds);
			tag_block_delete_all_elements(&cluster_data->sound_environments);
		}
	}

	tag_block_resize(cluster_data_block, structure_count);
}

static void fixup_scenario_datums(scenario *scenario)
{
	long object_type;

	for (object_type = 0; object_type < NUMBER_OF_OBJECT_TYPES; object_type++)
	{
		object_type_definition *definition = object_type_definition_get(object_type);

		if (definition->placement_tag_block_offset != NONE && definition->palette_tag_block_offset != NONE)
		{
			long datum_size;
			tag_block *datums = scenario_get_object_type_scenario_datums(scenario, object_type, &datum_size);
			long datum_index;

			for (datum_index = 0; datum_index < datums->count; datum_index++)
			{
				s_scenario_object *scenario_object = (s_scenario_object *)tag_block_get_element_with_size(datums, datum_index, datum_size);

				if (IN_RANGE(scenario_object->object.environment_object_index, 0, scenario->environment_objects.count - 1))
				{
					scenario_environment_object *environment_object = TAG_BLOCK_GET_ELEMENT(&scenario->environment_objects, scenario_object->object.environment_object_index, scenario_environment_object);

					if (environment_object->object_type != object_type || environment_object->object_index != datum_index)
					{
						scenario_object->object.environment_object_index = NONE;
					}
				}
			}
		}
	}
}

static s_scenario_object *find_scenario_object_from_environment_object(scenario *scenario, scenario_environment_object const *environment_object)
{
	s_scenario_object *scenario_object = NULL;

	if (environment_object->object_type != NONE)
	{
		object_type_definition *definition = object_type_definition_get(environment_object->object_type);

		if (definition->placement_tag_block_offset != NONE && definition->palette_tag_block_offset != NONE)
		{
			long datum_size;
			tag_block *datums = scenario_get_object_type_scenario_datums(scenario, environment_object->object_type, &datum_size);

			if (IN_RANGE(environment_object->object_index, 0, datums->count))
			{
				scenario_object = (s_scenario_object *)tag_block_get_element_with_size(datums, environment_object->object_index, datum_size);
			}
		}
	}

	return scenario_object;
}

static char *format_netgame_flags(long tag_index, tag_block *block, long element_index, char *string)
{
	scenario_netgame_flag *flag = TAG_BLOCK_GET_ELEMENT(block, element_index, scenario_netgame_flag);
	char const *type_name = "unknown";

	switch (flag->type)
	{
		case _netgame_flag_ctf_flag:
			type_name = "netgame_flag_ctf_flag";
			break;
		case _netgame_flag_ctf_vehicle:
			type_name = "netgame_flag_ctf_vehicle";
			break;
		case _netgame_flag_oddball_ball_spawn:
			type_name = "netgame_flag_oddball_ball_spawn";
			break;
		case _netgame_flag_race_track:
			type_name = "netgame_flag_race_track";
			break;
		case _netgame_flag_race_vehicle:
			type_name = "netgame_flag_race_vehicle";
			break;
		case _netgame_flag_vegas_bank:
			type_name = "netgame_flag_vegas_bank";
			break;
		case _netgame_flag_teleporter_source:
			type_name = "netgame_flag_teleporter_source";
			break;
		case _netgame_flag_teleporter_target:
			type_name = "netgame_flag_teleporter_target";
			break;
		case _netgame_flag_hill:
			type_name = "netgame_flag_hill";
			break;
	}

	sprintf(string, "%s #%d", type_name, flag->team_index);

	return string;
}

static char *format_netgame_equipment(long tag_index, tag_block *block, long element_index, char *string)
{
	scenario_netgame_equipment *equipment = TAG_BLOCK_GET_ELEMENT(block, element_index, scenario_netgame_equipment);
	char const *game_type_name = "unknown";
	char const *more_game_types = "";
	char const *item_collection_name = "";
	char const *character;

	switch (equipment->game_type[0])
	{
		case 0:
			game_type_name = "none";
			break;
		case 1:
			game_type_name = "ctf";
			break;
		case 2:
			game_type_name = "slayer";
			break;
		case 3:
			game_type_name = "oddball";
			break;
		case 4:
			game_type_name = "king of the hill";
			break;
		case 5:
			game_type_name = "race";
			break;
		case 6:
			game_type_name = "terminator";
			break;
		case 7:
			game_type_name = "stub";
			break;
		case 8:
			game_type_name = "ignored1";
			break;
		case 9:
			game_type_name = "ignored2";
			break;
		case 10:
			game_type_name = "ignored3";
			break;
		case 11:
			game_type_name = "ignored4";
			break;
		case 12:
			game_type_name = "all games";
			break;
		case 13:
			game_type_name = "all except ctf";
			break;
		case 14:
			game_type_name = "all except race & ctf";
			break;
	}

	if (equipment->game_type[1])
	{
		more_game_types = "*";
	}

	if (equipment->game_type[2])
	{
		more_game_types = "*";
	}

	if (equipment->game_type[3])
	{
		more_game_types = "*";
	}

	for (character = equipment->item_collection.name; *character; character++)
	{
		if (*character == '\\' || *character == '/')
		{
			item_collection_name = character + 1;
		}
	}

	sprintf(string, "%s %s %s", game_type_name, more_game_types, item_collection_name);

	return string;
}

static bool scenario_environment_object_postprocess(long tag_index, scenario_environment_object *environment_object, bool for_editing)
{
	if (environment_object->object_definition_tag != NONE && environment_object->structure_bsp_index != NONE)
	{
		environment_object->object_type = object_type_from_group_tag(environment_object->object_definition_tag);

		if (environment_object->object_type == NONE && environment_object->object_index != NONE)
		{
			error(_error_silent, "scenario environment object with ID '%d' invalid", environment_object->unique_id);
		}
	}
	else
	{
		environment_object->object_type = NONE;
	}

	return true;
}

static bool scenario_environment_object_custom_search_matches_definition(tag_field const *block_index_field, tag_block_definition const *block_definition)
{
	bool matches = false;
	long object_type;

	for (object_type = 0; object_type < NUMBER_OF_OBJECT_TYPES; object_type++)
	{
		if (object_type_definition_get(object_type)->placement_tag_block_definition == block_definition)
		{
			matches = true;
			break;
		}
	}

	return matches;
}

tag_block *scenario_environment_object_find_object_block(long tag_index, scenario_environment_object const *environment_object)
{
	tag_block *object_block = NULL;
	short object_type = object_type_from_group_tag(environment_object->object_definition_tag);

	if (object_type != NONE)
	{
		object_type_definition *definition = object_type_definition_get(object_type);

		if (definition->placement_tag_block_offset != NONE)
		{
			if (tag_get_group_tag(tag_index) == SCENARIO_GROUP_TAG)
			{
				object_block = scenario_get_object_type_scenario_datums(scenario_get(tag_index), object_type, NULL);
			}
			else if (definition->placement_tag_block_definition)
			{
				/* a scenario resource */
				tag_block *root_block = tag_get_root_block(tag_index);
				tag_field_scan_state scan_state;

				tag_field_scan_state_new(&scan_state, root_block->definition->current_field_set->field_ptr, root_block->address);
				tag_field_scan_state_add_field_type(&scan_state, _field_block);

				while (tag_field_scan(&scan_state))
				{
					if (scan_state.field->definition == definition->placement_tag_block_definition)
					{
						object_block = (tag_block *)scan_state.address;
						break;
					}
				}
			}
		}
	}

	return object_block;
}

static void resolve_environment_object_references(long tag_index, scenario *scenario)
{
	long environment_object_count = scenario->environment_objects.count;
	long environment_object_index;

	for (environment_object_index = 0; environment_object_index < environment_object_count; environment_object_index++)
	{
		scenario_environment_object *environment_object = TAG_BLOCK_GET_ELEMENT(&scenario->environment_objects, environment_object_index, scenario_environment_object);

		if (environment_object->object_type != NONE)
		{
			s_scenario_object *scenario_object = find_scenario_object_from_environment_object(scenario, environment_object);

			if (scenario_object)
			{
				if (scenario_object->object.environment_object_index != NONE && scenario_object->object.environment_object_index != environment_object_index)
				{
					error(_error_silent, "### WARNING fixing %s %d reference to environment object", object_type_get_name(environment_object->object_type), environment_object->object_index);
				}

				scenario_object->object.environment_object_index = environment_object_index;
			}
			else
			{
				environment_object->object_type = NONE;
				environment_object->object_index = NONE;
				error(_error_silent, "### WARNING cannot resolve environment object %d", environment_object_index);
			}
		}
	}
}

static tag_block *scenario_environment_object_custom_search_object_block(long tag_index, tag_field const *block_index_field, void const *block_index_reference, void const *parent_element_address)
{
	match_assert(THIS_FILE, 2031, block_index_field==PIN(block_index_field, scenario_environment_object_block_fields, scenario_environment_object_block_fields+NUMBEROF(scenario_environment_object_block_fields)));

	return scenario_environment_object_find_object_block(tag_index, (scenario_environment_object const *)parent_element_address);
}

static bool scenario_postprocess(long tag_index, bool for_editing)
{
	scenario *scenario = scenario_get(tag_index);
	short structure_reference_index;

	if (!game_in_editor() && !for_editing)
	{
		merge_scenario(tag_index, scenario);
	}

	if (!for_editing)
	{
		merge_scenario_resources(tag_index);
		fixup_scenario_datums(scenario);
		resolve_environment_object_references(tag_index, scenario);
	}

	scenario_placement_postprocess_object_names(scenario, for_editing);
	ai_scenario_postprocess(scenario, for_editing);
	scenario_build_bsp_switch_triggers(tag_index, for_editing);

	/* old scenarios have only one structure */
	if (scenario->structure_bsp_references.count == 0 && strlen(scenario->old_structure_bsp_reference.name) > 0)
	{
		tag_block_resize(&scenario->structure_bsp_references, 1);
		tag_reference_set(&TAG_BLOCK_GET_ELEMENT(&scenario->structure_bsp_references, 0, scenario_structure_bsp_reference)->structure_bsp, scenario->old_structure_bsp_reference.group_tag, scenario->old_structure_bsp_reference.name);
	}

	for (structure_reference_index = 0; structure_reference_index < scenario->structure_bsp_references.count; structure_reference_index++)
	{
		scenario_structure_bsp_reference *structure_reference = TAG_BLOCK_GET_ELEMENT(&scenario->structure_bsp_references, structure_reference_index, scenario_structure_bsp_reference);
		short other_reference_index;

		for (other_reference_index = structure_reference_index + 1; other_reference_index < scenario->structure_bsp_references.count; other_reference_index++)
		{
			scenario_structure_bsp_reference *other_reference = TAG_BLOCK_GET_ELEMENT(&scenario->structure_bsp_references, other_reference_index, scenario_structure_bsp_reference);

			if (!csstricmp(structure_reference->structure_bsp.name, other_reference->structure_bsp.name))
			{
				error(_error_silent, "### ERROR the scenario '%s' refers to the structure bsp '%s' twice", tag_get_name(tag_index), structure_reference->structure_bsp.name);
			}
		}
	}

	if (!for_editing)
	{
		update_scenario_cluster_data(tag_index);
	}

	return true;
}
