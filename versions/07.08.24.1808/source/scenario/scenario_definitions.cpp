/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai_scenario_definitions.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"

#include "cseries/cseries_errors.h"
#include "cseries/sort.h"
#include "decorators/decorator_definitions.h"
#include "decorators/decorators.h"
#include "editor/editor_stubs.h"
#include "effects/decal_definitions.h"
#include "game/game_engine_util.h"
#include "hs/hs.h"
#include "hs/hs_scenario_definitions.h"
#include "interface/hud_messaging_definitions.h"
#include "items/item_definitions.h"
#include "main/console.h"
#include "main/level_definitions.h"
#include "math/real_math.h"
#include "memory/array.h"
#include "memory/crc.h"
#include "memory/static_arrays.h"
#include "objects/crate_definitions.h"
#include "objects/crates.h"
#include "objects/object_placement.h"
#include "objects/object_scenario_definitions.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "objects/scenery_definitions.h"
#include "physics/havok_utilities.h"
#include "scenario/fog_definitions.h"
#include "scenario/scenario.h"
#include "scenario/scenario_constants.h"
#include "scenario/scenario_definitions.h"
#include "scenario/scenario_fog.h"
#include "scenario/scenario_interpolators.h"
#include "scenario/scenario_kill_trigger_volumes.h"
#include "scenario/scenario_object_definitions.h"
#include "scenario/scenario_resource_definitions.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structure_runtime_decals.h"
#include "tag_files/editor_block_filter.h"
#include "tag_files/files.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_field_scan.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_dependencies.h"
#include "tag_files/tag_group_editing.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "text/text_group.h"
#include "units/vehicle_definitions.h"

#include <algorithm>
#include <malloc.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "architect/h2alang/h2alang.h"

/* ---------- constants */

#define THIS_FILE "..\\scenario\\scenario_definitions.cpp"

enum
{
	MAXIMUM_FUNCTIONS_PER_SCENARIO = 32,
	MAXIMUM_ENVIRONMENT_OBJECTS_PER_SCENARIO = 4096,
	MAXIMUM_SCENARIO_NETGAME_EQUIPMENT_PER_SCENARIO = 100,
	MAXIMUM_SCENARIO_STARTING_EQUIPMENT_PER_SCENARIO = 200,
	MAXIMUM_SCENARIO_NETPOINTS_PER_SCENARIO = 200,
	MAXIMUM_SCENARIO_PLAYERS_PER_BLOCK = 256,
	MAXIMUM_ATMOSPHERIC_FOG_PALETTE_ENTRIES_PER_SCENARIO = 127,
	MAXIMUM_PLANAR_FOG_PALETTE_ENTRIES_PER_SCENARIO = 127,
	MAXIMUM_DECAL_PALETTES_PER_SCENARIO = 128,
	MAXIMUM_DECALS_PER_SCENARIO = 65536,
	MAXIMUM_DETAIL_OBJECT_LAYERS_PER_STRUCTURE = 32,
	MAXIMUM_CUTSCENE_FLAGS_PER_SCENARIO = 512,
	MAXIMUM_CUTSCENE_CAMERA_POINTS_PER_SCENARIO = 512,
	MAXIMUM_SKIES_PER_SCENARIO = 32,
	MAXIMUM_STRUCTURE_BSPS_PER_SCENARIO = 16,
	MAXIMUM_CHILD_SCENARIOS_PER_SCENARIO = 16,
	MAXIMUM_EDITOR_SCENARIO_DATA_SIZE = 65536,
	MAXIMUM_EDITOR_COMMENTS = 65536,
	MAXIMUM_STATIC_SPAWN_ZONES_PER_SCENARIO = 128,

	k_maximum_mixers_per_scenario_atmospheric_fog_palette_entry = 2,
	k_maximum_number_of_dynamic_spawn_zones = 32,
	k_maximum_structure_bsp_spherical_harmonic_lighting_points = 32768,
	k_maximum_mopp_code_size = 1048576,
	k_maximum_interpolators_per_scenario = 16,
	k_maximum_screen_effect_references_per_scenario = 16,
	k_maximum_simulation_definition_table_elements_per_scenario = 512
};

#define k_object_types_with_permutation (FLAG(_object_type_biped) | FLAG(_object_type_vehicle) | FLAG(_object_type_weapon) | FLAG(_object_type_scenery) | FLAG(_object_type_crate))

enum
{
	k_maximum_identifier_salt = MASK(18),
	k_identifier_time_mask = MASK(24) & ~MASK(10),
	k_identifier_time_shift = 8,

	k_maximum_scenery_palette_entries = 256,
	k_maximum_scenery_per_scenario = 2000,
	k_maximum_structure_objects = 16384
};

/* netpoints before version 2 */
enum e_old_netpoint_type
{
	_old_netpoint_type_ctf_flag = 0,
	_old_netpoint_type_ctf_vehicle,
	_old_netpoint_type_oddball_ball_spawn,
	_old_netpoint_type_race_track,
	_old_netpoint_type_race_vehicle,
	_old_netpoint_type_headhunter_bin,
	_old_netpoint_type_teleporter_source,
	_old_netpoint_type_teleporter_destination,
	_old_netpoint_type_hill,
	_old_netpoint_type_territories,
	_old_netpoint_type_assault_bomb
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

struct scenario_netpoint_v1
{
	real_point3d position;
	real facing;
	short type;
	short team_index;
	tag_reference weapon_group;
	string_id spawn_object_name;
	string_id spawn_marker_name;
	string_id optional_flag_name;
	long unused[25];
};

struct scenario_trigger_volume_v0
{
	short type;
	word pad;
	char name[32];
	long unused0[3];

	/* type 1 */
	real_vector3d forward;
	real_vector3d up;

	union
	{
		/* type 0 */
		real_rectangle3d bounds;

		/* type 1 */
		struct
		{
			real_point3d position;
			real_vector3d extents;
		} box;
	};

	long unused1;
};

struct s_scenario_simulation_definition_table_element
{
	long definition_index;
};

/* Brings the objects that come from a structure bsp (from the markers in its MAX file) up to date in the scenario. */
class c_structure_object_updater
{
public:
	c_structure_object_updater(long scenario_index, long structure_bsp_index, short structure_bsp_reference_index);

private:
	/* an object whose type changed: it goes from the block of one type to that of another */
	struct s_moved_object
	{
		s_scenario_object_with_permutation scenario_object;
		long index;
		bool has_permutation;
	};

	void report_error(e_object_type object_type, char const *message);
	long get_palette_entry_index(e_object_type object_type, tag_block *palette, structure_environment_object_palette_entry const *structure_palette_entry);
	long find_structure_object(long unique_id);
	long find_moved_object(long structure_object_index);
	void update_object(s_scenario_object *scenario_object, structure_environment_object const *structure_object, array_template<long> const *structure_to_scenario_palette_map);
	void create_objects(e_object_type object_type, array_template<long> const *structure_to_scenario_palette_map);
	void update_palette(e_object_type object_type, array_template<long> *structure_to_scenario_palette_map);
	void update_objects(e_object_type object_type, array_template<long> const *structure_to_scenario_palette_map);

	unsigned long m_valid_structure_objects[BIT_VECTOR_SIZE_IN_LONGS(k_maximum_structure_objects)];
	array_template<s_moved_object> m_moved_objects;
	long m_scenario_index;
	long m_structure_bsp_index;
	short m_structure_bsp_reference_index;
};

typedef tag_reference *(*get_bsp_reference_proc)(void *element_address);
typedef void (*reset_slave_element_proc)(void *element_address);

/* ---------- prototypes */

long scenario_object_identifier_build(__int64 time, long salt);
static bool load_old_netpoint(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static bool load_old_trigger_volume(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static bool trigger_volume_postprocess(long tag_index, void *element, bool for_editing);
static bool load_old_scenario_structure_bsp_reference(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static bool load_old_scenario(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static bool load_old_scenario_v2(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static wchar_t *format_scenario_level_data(long tag_index, tag_block *block, long element_index, wchar_t *string, long string_size);
static bool bsp_switch_transition_volume_compare(void const *a, void const *b, void const *compare_data);
void scenario_build_bsp_switch_triggers(long tag_index, bool for_editing);
static bool scenario_block_postprocess(long tag_index, void *element, bool for_editing);
static long tag_block_find_string_id(string_id name, tag_block const *block, long name_offset);
static bool scenario_block_can_be_merged(tag_block *block);
static void merge_scenario(long tag_index, scenario *scenario);
static void merge_scenario_resources(long tag_index);
static void scenario_match_block_with_structure_bsps(long tag_index, tag_block *slave_block, get_bsp_reference_proc get_bsp_reference, reset_slave_element_proc reset_slave_element);
static tag_reference *scenario_cluster_data_get_bsp_reference(void *element_address);
static void scenario_cluster_data_reset(void *element_address);
static tag_reference *scenario_structure_bsp_lighting_get_bsp_reference(void *element_address);
static void scenario_structure_bsp_lighting_reset(void *element_address);
static wchar_t *format_netpoint(long tag_index, tag_block *block, long element_index, wchar_t *string, long string_size);
static wchar_t *format_netgame_equipment(long tag_index, tag_block *block, long element_index, wchar_t *string, long string_size);
static void scenario_convert_simulated_scenery_to_crates(long tag_index);
static void scenario_postprocess_object_identifiers(long tag_index);
long scenario_new_object_identifier(long tag_index, e_object_type object_type);
static bool scenario_object_name_postprocess(long tag_index, void *element, bool for_editing);
static tag_block *scenario_object_name_search_object_block(long tag_index, tag_field const *field, void const *block_index_reference, void const *element_address);
static bool scenario_object_name_search_matches_definition(tag_field const *field, tag_block_definition const *block_definition);
static void scenario_update_level_data(scenario *scenario);
static bool scenario_patch_file_write(char const *scenario_name, s_scenario_patch_file_header const *patch_header, s_scenario_patch_file const *patch_file);
static bool scenario_postprocess(long tag_index, bool for_editing);

/* ---------- globals */

extern tag_block_definition scenario_trigger_volume_block;

/* definitions of other files */
extern tag_reference_definition scenario_screen_effect_reference_screen_effect_reference;
extern tag_block_definition decorator_placement_definition_block;
extern tag_reference_definition global_lighting_variables_reference;
extern tag_block_definition g_null_block;
extern enum_definition scenario_function_enum;
extern enum_definition scenario_function_map_to_enum;
extern tag_block_definition global_ui_campaign_level_block;
extern tag_block_definition global_ui_multiplayer_level_block;
extern tag_reference_definition sound_globals_sound_effects_reference;
extern tag_block_definition scenario_resources_block;
extern tag_block_definition ai_scene_block;
extern tag_block_definition ai_scenario_mission_dialogue_block;
extern tag_block_definition style_palette_block;
extern tag_reference_definition scenario_detail_object_collection_palette_name_reference;
extern s_block_index_custom_search_definition scenario_object_names_search;
extern tag_block_definition dont_use_me_scenario_environment_object_block;
extern tag_block_definition structure_bsp_weather_palette_block;
extern tag_block_definition structure_bsp_background_sound_palette_block;
extern tag_block_definition structure_bsp_sound_environment_palette_block;
extern enum_definition scenario_players_campaign_player_type_enum;
extern tag_reference_definition global_multilingual_unicode_string_list_reference;
extern tag_struct_definition scalar_function_struct;
extern tag_block_definition predicted_resource_block;
extern tag_block_definition actor_palette_block;
extern tag_block_definition character_palette_block;
extern tag_block_definition ai_animation_reference_block;
extern tag_block_definition ai_script_reference_block;
extern tag_block_definition ai_recording_reference_block;
extern tag_block_definition ai_conversation_block;
extern s_block_index_custom_search_definition scenario_scenery_datum_struct_v2_runtime_scenery_object_search;
extern tag_struct_definition scenario_object_id_struct;
extern tag_block_definition pathfinding_data_block;
extern tag_block_definition squad_groups_block;
extern tag_block_definition squads_block;
extern tag_block_definition flock_definition_block;
extern tag_block_definition triggers_block;
extern tag_block_definition orders_block;
extern tag_block_definition cs_script_data_block;
extern tag_block_definition zone_block;
extern tag_block_definition hs_scripts_block;
extern tag_block_definition hs_globals_block;
extern tag_block_definition hs_references_block;
extern tag_block_definition hs_source_files_block;
extern tag_data_definition hs_syntax_data_definition;
extern tag_data_definition hs_string_data_definition;
extern tag_block_definition hs_unit_seat_block;
extern tag_block_definition recorded_animation_block;
extern tag_block_definition g_scenario_editor_folder_block;
extern flags_definition scenario_cutscene_camera_flags;
extern enum_definition scenario_cutscene_camera_types;
extern tag_block_definition scenario_cutscene_title_block;

static s_block_index_custom_search_definition scenario_object_names_search =
{
	scenario_object_name_search_object_block,
	scenario_object_name_search_matches_definition
};

/* ---------- definitions */

TAG_ENUM(scenario_function_bounds_mode_enum, NUMBER_OF_SCENARIO_FUNCTION_BOUNDS_MODES)
{
	"clip",
	"clip and normalize",
	"scale to fit"
};

TAG_FLAGS(scenario_function_flags, NUMBER_OF_SCENARIO_FUNCTION_FLAGS)
{
	"scripted#the level script will set this value; the other settings here will be ignored.",
	"invert#result of function is one minus actual result",
	"additive",
	"always active#function does not deactivate when at or below lower bound"
};

GLOBAL_TAG_BLOCK(scenario_function_block, MAXIMUM_FUNCTIONS_PER_SCENARIO, sizeof(struct scenario_function), NULL, NULL, NULL)
{
	{ _field_long_flags, "flags", &scenario_function_flags },
	{ _field_string, "name^" },
	{ _field_real, "period:seconds#this is the period for the above function (lower values make the function oscillate quickly, higher values make it oscillate slowly)" },
	{ _field_short_block_index, "scale period by#multiply this function by the above period", &scenario_function_block },
	{ _field_enum, "function", &scenario_function_enum },
	{ _field_short_block_index, "scale function by#multiply this function by the result of the above function", &scenario_function_block },
	{ _field_enum, "wobble function#the curve used for the wobble", &scenario_function_enum },
	{ _field_real, "wobble period:seconds#the length of time it takes for the magnitude of this function to complete a wobble" },
	{ _field_real, "wobble magnitude:percent#the amount of random wobble in the magnitude" },
	{ _field_real_fraction, "square wave threshold#if non-zero, all values above the square wave threshold are snapped to 1.0, and all values below it are snapped to 0.0 to create a square wave." },
	{ _field_short_integer, "step count#the number of discrete values to snap to (e.g., a step count of 5 would snap the function to 0.00,0.25,0.50,0.75 or 1.00)" },
	{ _field_enum, "map to", &scenario_function_map_to_enum },
	{ _field_short_integer, "sawtooth count#the number of times this function should repeat (e.g., a sawtooth count of 5 would give the function a value of 1.0 at each of 0.25,0.50,0.75 as well as at 1.0" },
	FIELD_PAD(2),
	{ _field_short_block_index, "scale result by#multiply this function (from a weapon, vehicle, etc.) final result of all of the above math", &scenario_function_block },
	{ _field_enum, "bounds mode#controls how the bounds, below, are used", &scenario_function_bounds_mode_enum },
	{ _field_real_fraction_bounds, "bounds" },
	FIELD_PAD(4),
	FIELD_PAD(2),
	{ _field_short_block_index, "turn off with#if the specified function is off, so is this function", &scenario_function_block },
	FIELD_PAD(16),
	FIELD_PAD(16),
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(scenario_object_names_block, MAXIMUM_OBJECT_NAMES_PER_SCENARIO, sizeof(struct scenario_object_name), scenario_object_name_postprocess, NULL, NULL)
{
	{ _field_string, "name^" },
	{ _field_short_block_index, "", &scenario_scenery_datum_struct_v2_runtime_scenery_object_search },
	{ _field_short_block_index_custom_search, "", &scenario_object_names_search },
	FIELD_TERMINATOR
};

GLOBAL_TAG_ENUM(scenario_game_type_enum, 15)
{
	"none",
	"ctf",
	"slayer",
	"oddball",
	"king of the hill",
	"race",
	"headhunter",
	"juggernaut",
	"territories",
	"stub",
	"ignored3",
	"ignored4",
	"all games",
	"all except ctf",
	"all except race & ctf"
};

/* 2007 has the numbers of string resources in the definitions of enumerations and flags. The tag definitions here still have the text of 2004. */
class c_spawn_point_block_filter : public c_editor_block_filter
{
public:
	virtual long get_value_count()
	{
		return scenario_game_type_enum.count;
	}

	virtual long get_value(long index)
	{
		return index;
	}

	virtual void get_value_name(long index, wchar_t *name, unsigned long name_size)
	{
		if (IN_RANGE(index, 0, scenario_game_type_enum.count - 1) && scenario_game_type_enum.strings[index])
		{
			csstrnzcpy(name, c_string_resource(scenario_game_type_enum.strings[index]).c_str(), name_size);
		}
		else
		{
			csstrnzcpy(name, c_string_resource(557).c_str(), name_size);
		}
	}

	virtual bool element_has_value(void const *element, long value)
	{
		scenario_player const *player = (scenario_player const *)element;
		bool has_value = false;

		for (long index = 0, count = NUMBEROF(player->game_types); index < count; index++)
		{
			if (player->game_types[index] == value)
			{
				has_value = true;
				break;
			}
		}

		return has_value;
	}

	virtual void element_set_value(void *element, long value)
	{
		scenario_player *player = (scenario_player *)element;

		player->game_types[0] = (short)value;
	}
};

static c_spawn_point_block_filter scenario_player_game_type_filter;

static TAG_REFERENCE_DEFINITION(item_collection_reference, ITEM_COLLECTION_DEFINITION_TAG);

TAG_ENUM(scenario_netpoint_type_enum, 19)
{
	"CTF flag spawn",
	"CTF flag return",
	"Assault bomb spawn",
	"Assault bomb return",
	"Oddball spawn",
	"unused",
	"Race checkpoint",
	"Teleporter (src)",
	"Teleporter (dest)",
	"Headhunter bin",
	"Territories flag",
	"King Hill 0",
	"King Hill 1",
	"King Hill 2",
	"King Hill 3",
	"King Hill 4",
	"King Hill 5",
	"King Hill 6",
	"King Hill 7"
};

TAG_FLAGS(scenario_netgame_equipment_flags, 2)
{
	"levitate",
	"destroy existing on new spawn"
};

TAG_ENUM(scenario_netgame_equipment_respawn_timer_starts_enum, 2)
{
	"on pick up",
	"on body depletion"
};

static unsigned long scenario_netgame_equipment_item_vehicle_collection_reference_group_tags[] = { ITEM_COLLECTION_DEFINITION_TAG, VEHICLE_COLLECTION_DEFINITION_TAG, NONE };
static tag_reference_definition scenario_netgame_equipment_item_vehicle_collection_reference = { 0, NONE, scenario_netgame_equipment_item_vehicle_collection_reference_group_tags };

GLOBAL_TAG_ENUM(scenario_team_designator_enum, 9)
{
	"Alpha",
	"Bravo",
	"Charlie",
	"Delta",
	"Echo",
	"Foxtrot",
	"Golf",
	"Hotel",
	"NEUTRAL"
};

TAG_ENUM(scenario_netgame_equipment_classification_enum, 10)
{
	"weapon",
	"primary light land",
	"secondary light land",
	"primary heavy land",
	"primary flying",
	"secondary heavy land",
	"primary turret",
	"secondary turret",
	"grenade",
	"powerup"
};

TAG_STRUCT_HEADERLESS(static, scenario_netgame_equipment_orientation_struct, 'ntor', "", sizeof(real), sizeof(real_euler_angles3d))
{
	{ _field_real_euler_angles3d, "orientation" },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(scenario_netgame_equipment_block, MAXIMUM_SCENARIO_NETGAME_EQUIPMENT_PER_SCENARIO, sizeof(struct scenario_netgame_equipment), NULL, format_netgame_equipment, NULL)
{
	{ _field_long_flags, "flags", &scenario_netgame_equipment_flags },
	{ _field_enum, "type 0", &scenario_game_type_enum },
	{ _field_enum, "type 1", &scenario_game_type_enum },
	{ _field_enum, "type 2", &scenario_game_type_enum },
	{ _field_enum, "type 3", &scenario_game_type_enum },
	FIELD_PAD(2),
	{ _field_short_integer, "spawn time (in seconds, 0 = default)" },
	{ _field_short_integer, "respawn on empty time:seconds" },
	{ _field_enum, "respawn timer starts", &scenario_netgame_equipment_respawn_timer_starts_enum },
	{ _field_char_enum, "classification", &scenario_netgame_equipment_classification_enum },
	FIELD_PAD(3),
	FIELD_PAD(40),
	{ _field_real_point3d, "position" },
	{ _field_struct, "orienation", &scenario_netgame_equipment_orientation_struct },
	{ _field_tag_reference, "item/vehicle collection", &scenario_netgame_equipment_item_vehicle_collection_reference },
	FIELD_PAD(48),
	FIELD_TERMINATOR
};

TAG_FLAGS(scenario_starting_equipment_flags, 2)
{
	"no grenades",
	"plasma grenades"
};

TAG_BLOCK(scenario_starting_equipment_block, MAXIMUM_SCENARIO_STARTING_EQUIPMENT_PER_SCENARIO, sizeof(struct scenario_starting_equipment), NULL, NULL, NULL)
{
	{ _field_long_flags, "flags", &scenario_starting_equipment_flags },
	{ _field_enum, "type 0", &scenario_game_type_enum },
	{ _field_enum, "type 1", &scenario_game_type_enum },
	{ _field_enum, "type 2", &scenario_game_type_enum },
	{ _field_enum, "type 3", &scenario_game_type_enum },
	FIELD_PAD(48),
	{ _field_tag_reference, "item collection 1", &item_collection_reference },
	{ _field_tag_reference, "item collection 2", &item_collection_reference },
	{ _field_tag_reference, "item collection 3", &item_collection_reference },
	{ _field_tag_reference, "item collection 4", &item_collection_reference },
	{ _field_tag_reference, "item collection 5", &item_collection_reference },
	{ _field_tag_reference, "item collection 6", &item_collection_reference },
	FIELD_PAD(48),
	FIELD_TERMINATOR
};

TAG_FLAGS(scenario_netpoint_flags, 3)
{
	"multi flag/bomb",
	"single flag/bomb",
	"neutral flag/bomb"
};

static tag_field scenario_netpoint_fields_v1[] =
{
	{ _field_real_point3d, "position" },
	{ _field_angle, "facing:degress" },
	FIELD_CUSTOM('filx'),
	{ _field_enum, "type", &scenario_netpoint_type_enum },
	{ _field_enum, "team designator", &scenario_team_designator_enum },
	{ _field_tag_reference, "weapon group", &item_collection_reference },
	{ _field_string_id, "spawn object name" },
	{ _field_string_id, "spawn marker name" },
	{ _field_string_id, "optional flag name" },
	FIELD_PAD(100),
	FIELD_TERMINATOR
};

static tag_field scenario_netpoint_fields_v2[] =
{
	{ _field_real_point3d, "position" },
	{ _field_angle, "facing:degress" },
	FIELD_CUSTOM('filx'),
	{ _field_enum, "type", &scenario_netpoint_type_enum },
	{ _field_enum, "team designator", &scenario_team_designator_enum },
	{ _field_short_integer, "identifier" },
	{ _field_word_flags, "flags", &scenario_netpoint_flags },
	{ _field_string_id, "" },
	{ _field_string_id, "" },
	FIELD_TERMINATOR
};

static tag_field_set scenario_netpoints_block_field_sets[] =
{
	TAG_FIELD_SET(scenario_netpoint_fields_v1, 0, load_old_netpoint, sizeof(scenario_netpoint_v1)),
	TAG_FIELD_SET(scenario_netpoint_fields_v2, 0, NULL, sizeof(scenario_netpoint))
};

static TAG_BLOCK_WITH_FIELD_SETS(scenario_netpoints_block, "scenario_netpoints_block", MAXIMUM_SCENARIO_NETPOINTS_PER_SCENARIO, scenario_netpoints_block_field_sets, NULL, format_netpoint, NULL, NULL);

static TAG_REFERENCE_DEFINITION(starting_profile_weapon_reference, WEAPON_DEFINITION_TAG);

TAG_BLOCK(scenario_profiles_block, MAXIMUM_SCENARIO_PLAYERS_PER_BLOCK, sizeof(struct scenario_starting_profile), NULL, NULL, NULL)
{
	{ _field_string, "name^" },
	{ _field_real_fraction, "starting health damage:[0,1]" },
	{ _field_real_fraction, "starting shield damage:[0,1]" },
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
	FIELD_USELESS_PAD(20),
	FIELD_TERMINATOR
};

static TAG_REFERENCE_DEFINITION(scenario_atmospheric_fog_palette_patchy_fog_reference, PATCHY_FOG_DEFINITION_TAG);

static TAG_REFERENCE_DEFINITION(scenario_planar_fog_palette_planar_fog_reference, PLANAR_FOG_DEFINITION_TAG);

TAG_BLOCK_NAMED(scenario_atmospheric_fog_mixer_block, "mixers", k_maximum_mixers_per_scenario_atmospheric_fog_palette_entry, sizeof(s_scenario_atmospheric_fog_mixer), NULL, NULL, NULL)
{
	FIELD_PAD(4),
	{ _field_string_id, "atmospheric fog source:from scenario atmospheric fog palette" },
	{ _field_string_id, "interpolator:from scenario interpolators" },
	FIELD_SKIP(2),
	FIELD_SKIP(2),
	FIELD_TERMINATOR
};

TAG_FLAGS(scenario_atmospheric_fog_palette_camera_immersion_flags, 5)
{
	"disable atmospheric fog",
	"disable secondary fog",
	"disable planar fog",
	"invert planar fog priorities",
	"disable water"
};

GLOBAL_TAG_BLOCK(scenario_atmospheric_fog_palette, MAXIMUM_ATMOSPHERIC_FOG_PALETTE_ENTRIES_PER_SCENARIO, sizeof(s_scenario_atmospheric_fog_palette_entry), NULL, NULL, NULL)
{
	{ _field_string_id, "name^" },
	FIELD_EXPLANATION("ATMOSPHERIC FOG", ""),
	{ _field_real_rgb_color, "color" },
	{ _field_real, "spread distance:world units#how far fog spreads into adjacent clusters - 0 defaults to 1" },
	FIELD_PAD(4),
	{ _field_real_fraction, "maximum density:[0,1]#fog density is clamped to this value" },
	{ _field_real, "start distance:world units#before this distance there is no fog" },
	{ _field_real, "opaque distance:world units#the fog becomes opaque (maximum density) at this distance from the viewer" },
	FIELD_EXPLANATION("SECONDARY FOG", ""),
	{ _field_real_rgb_color, "color" },
	FIELD_PAD(4),
	{ _field_real_fraction, "maximum density:[0,1]#fog density is clamped to this value" },
	{ _field_real, "start distance:world units#before this distance there is no fog" },
	{ _field_real, "opaque distance:world units#the fog becomes opaque (maximum density) at this distance from the viewer" },
	FIELD_PAD(4),
	FIELD_EXPLANATION("PLANAR FOG OVERRIDE", "Planar fog, if present, is interpolated towards these values."),
	{ _field_real_rgb_color, "planar color" },
	{ _field_real_fraction, "planar max density:[0,1]" },
	{ _field_real_fraction, "planar override amount:[0,1]" },
	{ _field_real, "planar min distance bias:world units#don't ask" },
	FIELD_PAD(44),
	FIELD_EXPLANATION("PATCHY FOG", ""),
	{ _field_real_rgb_color, "patchy color" },
	FIELD_PAD(12),
	{ _field_real_fraction_bounds, "patchy density:[0,1]" },
	{ _field_real_bounds, "patchy distance:world units" },
	FIELD_PAD(32),
	{ _field_tag_reference, "patchy fog", &scenario_atmospheric_fog_palette_patchy_fog_reference },
	{ _field_block, "mixers", &scenario_atmospheric_fog_mixer_block },
	FIELD_EXPLANATION("BLOOM OVERRIDE", ""),
	{ _field_real_fraction, "amount:[0,1]" },
	{ _field_real_fraction, "threshold:[0,1]" },
	{ _field_real_fraction, "brightness:[0,1]" },
	{ _field_real, "gamma power" },
	FIELD_EXPLANATION("CAMERA IMMERSION OVERRIDE", ""),
	{ _field_word_flags, "camera immersion flags", &scenario_atmospheric_fog_palette_camera_immersion_flags },
	FIELD_PAD(2),
	FIELD_TERMINATOR
};

TAG_BLOCK(scenario_planar_fog_palette, MAXIMUM_PLANAR_FOG_PALETTE_ENTRIES_PER_SCENARIO, sizeof(s_scenario_planar_fog_palette_entry), NULL, NULL, NULL)
{
	{ _field_string_id, "name^" },
	{ _field_tag_reference, "planar fog", &scenario_planar_fog_palette_planar_fog_reference },
	FIELD_PAD(2),
	FIELD_PAD(2),
	FIELD_TERMINATOR
};

TAG_ENUM(scenario_player_spawn_type_enum, 3)
{
	"both",
	"initial spawn only",
	"respawn only"
};

GLOBAL_TAG_BLOCK(scenario_players_block, MAXIMUM_SCENARIO_PLAYERS_PER_BLOCK, sizeof(struct scenario_player), NULL, NULL, NULL)
{
	{ _field_custom, NULL, &scenario_player_game_type_filter, 'cflt' },
	{ _field_real_point3d, "position" },
	{ _field_angle, "facing:degrees" },
	{ _field_enum, "team designator", &scenario_team_designator_enum },
	{ _field_short_integer, "bsp index" },
	{ _field_enum, "type 0", &scenario_game_type_enum },
	{ _field_enum, "type 1", &scenario_game_type_enum },
	{ _field_enum, "type 2", &scenario_game_type_enum },
	{ _field_enum, "type 3", &scenario_game_type_enum },
	{ _field_enum, "spawn type 0", &scenario_player_spawn_type_enum },
	{ _field_enum, "spawn type 1", &scenario_player_spawn_type_enum },
	{ _field_enum, "spawn type 2", &scenario_player_spawn_type_enum },
	{ _field_enum, "spawn type 3", &scenario_player_spawn_type_enum },
	{ _field_string_id, "" },
	{ _field_string_id, "" },
	{ _field_enum, "campaign player type", &scenario_players_campaign_player_type_enum },
	FIELD_PAD(6),
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(scenario_kill_trigger_volumes_block, MAXIMUM_TRIGGER_VOLUMES_PER_SCENARIO, sizeof(struct s_scenario_kill_trigger_volume), NULL, NULL, NULL)
{
	{ _field_short_block_index, "trigger volume", &scenario_trigger_volume_block },
	FIELD_TERMINATOR
};

static tag_field scenario_trigger_volume_fields_v0[] =
{
	{ _field_short_integer, "" },
	FIELD_PAD(2),
	{ _field_string, "name^" },
	{ _field_array_start, "", (void *)15 },
	{ _field_real, "" },
	FIELD_ARRAY_END,
	FIELD_PAD(4),
	FIELD_TERMINATOR
};

static tag_field scenario_trigger_volume_fields[] =
{
	{ _field_string_id, "name^" },
	{ _field_short_block_index, "object name", &scenario_object_names_block },
	FIELD_SKIP(2),
	{ _field_string_id, "node name" },
	{ _field_array_start, "", (void *)6 },
	{ _field_real, "" },
	FIELD_ARRAY_END,
	{ _field_real_point3d, "position" },
	{ _field_real_point3d, "extents" },
	FIELD_PAD(4),
	{ _field_short_block_index, "kill trigger volume*", &scenario_kill_trigger_volumes_block },
	FIELD_PAD(2),
	FIELD_TERMINATOR
};

static tag_field_set scenario_trigger_volume_block_field_sets[] =
{
	TAG_FIELD_SET(scenario_trigger_volume_fields_v0, 0, load_old_trigger_volume, sizeof(struct scenario_trigger_volume_v0)),
	TAG_FIELD_SET(scenario_trigger_volume_fields, 0, NULL, sizeof(struct scenario_trigger_volume))
};

TAG_BLOCK_WITH_FIELD_SETS(scenario_trigger_volume_block, "scenario_trigger_volume_block", MAXIMUM_TRIGGER_VOLUMES_PER_SCENARIO, scenario_trigger_volume_block_field_sets, trigger_volume_postprocess, NULL, NULL, NULL);

GLOBAL_TAG_BLOCK(scenario_bsp_switch_trigger_volume_block, MAXIMUM_TRIGGER_VOLUMES_PER_SCENARIO, sizeof(struct scenario_bsp_switch_trigger_volume), NULL, NULL, NULL)
{
	{ _field_short_block_index, "trigger volume", &scenario_trigger_volume_block },
	{ _field_short_integer, "source" },
	{ _field_short_integer, "destination" },
	FIELD_PAD(2),
	FIELD_PAD(2),
	FIELD_PAD(2),
	FIELD_PAD(2),
	FIELD_TERMINATOR
};

TAG_BLOCK(scenario_bsp_switch_transition_volume_block, MAXIMUM_TRIGGER_VOLUMES_PER_SCENARIO, sizeof(struct s_scenario_bsp_switch_transition_volume), NULL, NULL, NULL)
{
	{ _field_long_integer, "bsp index key" },
	{ _field_short_block_index, "trigger volume^", &scenario_trigger_volume_block },
	FIELD_PAD(2),
	FIELD_TERMINATOR
};

static TAG_REFERENCE_DEFINITION(scenario_decal_palette_reference, DECAL_DEFINITION_TAG);

GLOBAL_TAG_BLOCK(scenario_decal_palette_block, MAXIMUM_DECAL_PALETTES_PER_SCENARIO, sizeof(struct scenario_decal_palette_entry), NULL, NULL, NULL)
{
	{ _field_tag_reference, "reference^", &scenario_decal_palette_reference },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(scenario_decals_block, MAXIMUM_DECALS_PER_SCENARIO, sizeof(struct scenario_decal), NULL, NULL, NULL)
{
	{ _field_short_block_index, "decal type^", &scenario_decal_palette_block },
	{ _field_char_integer, "yaw[-127,127]*" },
	{ _field_char_integer, "pitch[-127,127]*" },
	{ _field_real_point3d, "position*" },
	FIELD_TERMINATOR
};

TAG_BLOCK(scenario_detail_object_collection_palette_block, MAXIMUM_DETAIL_OBJECT_LAYERS_PER_STRUCTURE, sizeof(struct scenario_detail_object_collection_palette_entry), NULL, NULL, NULL)
{
	{ _field_tag_reference, "name^", &scenario_detail_object_collection_palette_name_reference },
	FIELD_PAD(32),
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(scenario_cutscene_flag_block, MAXIMUM_CUTSCENE_FLAGS_PER_SCENARIO, sizeof(struct scenario_cutscene_flag), NULL, NULL, NULL)
{
	FIELD_PAD(4),
	{ _field_string, "name^" },
	{ _field_real_point3d, "position" },
	{ _field_real_euler_angles2d, "facing" },
	FIELD_USELESS_PAD(36),
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(scenario_cutscene_camera_point_block, MAXIMUM_CUTSCENE_CAMERA_POINTS_PER_SCENARIO, sizeof(struct scenario_cutscene_camera_point), NULL, NULL, NULL)
{
	{ _field_word_flags, "flags", &scenario_cutscene_camera_flags },
	{ _field_enum, "type", &scenario_cutscene_camera_types },
	{ _field_string, "name^" },
	FIELD_CUSTOM('cmed'),
	FIELD_USELESS_PAD(4),
	{ _field_real_point3d, "position" },
	{ _field_real_euler_angles3d, "orientation" },
	{ _field_angle, "" },
	FIELD_USELESS_PAD(36),
	FIELD_TERMINATOR
};

static TAG_REFERENCE_DEFINITION(scenario_sky_reference_definition, SKY_DEFINITION_TAG);

TAG_BLOCK(scenario_sky_reference_block, MAXIMUM_SKIES_PER_SCENARIO, sizeof(struct tag_reference), NULL, NULL, NULL)
{
	{ _field_tag_reference, "sky", &scenario_sky_reference_definition },
	FIELD_TERMINATOR
};

tag_reference_definition scenario_structure_bsp_reference_structure_bsp_reference = { FLAG(_tag_reference_non_resolving_bit), STRUCTURE_BSP_TAG };

static tag_reference_definition scenario_structure_bsp_reference_structure_lightmap_reference = { FLAG(_tag_reference_non_resolving_bit), STRUCTURE_LIGHTMAP_TAG };

static tag_field scenario_structure_bsp_reference_tags_v1[] =
{
	FIELD_PAD(16),
	{ _field_tag_reference, "structure bsp^", &scenario_structure_bsp_reference_structure_bsp_reference },
	FIELD_TERMINATOR
};

TAG_FLAGS(scenario_structure_bsp_reference_flags, 1)
{
	"default sky enabled"
};

static tag_field scenario_structure_bsp_reference_tags_v2[] =
{
	FIELD_PAD(16),
	{ _field_tag_reference, "structure bsp^", &scenario_structure_bsp_reference_structure_bsp_reference },
	{ _field_tag_reference, "structure lightmap^", &scenario_structure_bsp_reference_structure_lightmap_reference },
	FIELD_PAD(4),
	{ _field_real, "UNUSED radiance est. search distance" },
	FIELD_PAD(4),
	{ _field_real, "UNUSED luminels per world unit" },
	{ _field_real, "UNUSED output white reference" },
	FIELD_PAD(8),
	{ _field_word_flags, "flags", &scenario_structure_bsp_reference_flags },
	FIELD_PAD(2),
	{ _field_short_block_index, "default sky", &scenario_sky_reference_block },
	FIELD_PAD(2),
	FIELD_TERMINATOR
};

static tag_field_set scenario_structure_bsp_reference_block_field_sets[] =
{
	TAG_FIELD_SET(scenario_structure_bsp_reference_tags_v1, 0, load_old_scenario_structure_bsp_reference, sizeof(struct scenario_structure_bsp_reference_v1)),
	TAG_FIELD_SET(scenario_structure_bsp_reference_tags_v2, 0, NULL, sizeof(struct scenario_structure_bsp_reference))
};

TAG_BLOCK_WITH_FIELD_SETS(scenario_structure_bsp_reference_block, "scenario_structure_bsp_reference_block", MAXIMUM_STRUCTURE_BSPS_PER_SCENARIO, scenario_structure_bsp_reference_block_field_sets, NULL, NULL, NULL, NULL);

static TAG_REFERENCE_DEFINITION(child_scenario_reference, SCENARIO_GROUP_TAG);

GLOBAL_TAG_BLOCK(scenario_child_scenario_block, MAXIMUM_CHILD_SCENARIOS_PER_SCENARIO, sizeof(struct scenario_child_scenario_reference), NULL, NULL, NULL)
{
	{ _field_tag_reference, "child scenario", &child_scenario_reference },
	FIELD_PAD(16),
	FIELD_TERMINATOR
};

static TAG_REFERENCE_DEFINITION(scenario_game_globals_reference, GAME_GLOBALS_DEFINITION_TAG);

TAG_REFERENCE_DEFINITION(scenario_hud_messages_reference, HUD_STATE_MESSAGES_TAG);

TAG_ENUM(editor_comment_type_enum, 1)
{
	"generic"
};

TAG_DATA_DEFINITION(editor_scenario_data_definition, FLAG(_tag_data_not_in_cache_file_bit), 0, MAXIMUM_EDITOR_SCENARIO_DATA_SIZE, NULL, NULL);

GLOBAL_TAG_BLOCK(editor_comment_block, MAXIMUM_EDITOR_COMMENTS, sizeof(struct editor_comment_definition), NULL, NULL, NULL)
{
	{ _field_real_point3d, "position" },
	{ _field_long_enum, "", &editor_comment_type_enum },
	{ _field_string, "name^" },
	{ _field_long_string, "comment" },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(dont_use_me_scenario_environment_object_block, MAXIMUM_ENVIRONMENT_OBJECTS_PER_SCENARIO, sizeof(struct scenario_environment_object), NULL, NULL, NULL)
{
	FIELD_CUSTOM('envf'),
	{ _field_short_block_index, "bsp*", &scenario_structure_bsp_reference_block },
	{ _field_short_integer, "" },
	{ _field_long_integer, "unique id*" },
	FIELD_PAD(4),
	{ _field_tag, "object definition tag*" },
	{ _field_long_integer, "object*^" },
	FIELD_PAD(44),
	FIELD_TERMINATOR
};

GLOBAL_TAG_ENUM(scenario_type_enum, 5)
{
	"solo",
	"multiplayer",
	"main menu",
	"multiplayer shared",
	"single player shared"
};

GLOBAL_TAG_FLAGS(scenario_flags, 8)
{
	"cortana hack#sort cortana in front of other transparent geometry",
	"always draw sky#always draw sky 0, even if no +sky polygons are visible",
	"don't strip pathfinding#always leave pathfinding in, even for a multiplayer scenario",
	"symmetric multiplayer map",
	"quick loading (cinematic only) scenario",
	"characters use previous mission weapons",
	"lightmaps smooth palettes with neighbors",
	"snap to white at start"
};

GLOBAL_TAG_BLOCK(syntax_datum_block, k_maximum_hs_syntax_nodes_per_scenario, sizeof(struct hs_syntax_node), NULL, NULL, NULL)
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

TAG_BLOCK(scenario_cluster_background_sounds_block, MAXIMUM_CLUSTERS_PER_STRUCTURE, sizeof(s_scenario_cluster_property), NULL, NULL, NULL)
{
	{ _field_short_block_index, "type^", &structure_bsp_background_sound_palette_block },
	FIELD_PAD(2),
	FIELD_TERMINATOR
};

TAG_BLOCK(scenario_cluster_sound_environments_block, MAXIMUM_CLUSTERS_PER_STRUCTURE, sizeof(s_scenario_cluster_property), NULL, NULL, NULL)
{
	{ _field_short_block_index, "type^", &structure_bsp_sound_environment_palette_block },
	FIELD_PAD(2),
	FIELD_TERMINATOR
};

TAG_BLOCK(scenario_cluster_weather_properties_block, MAXIMUM_CLUSTERS_PER_STRUCTURE, sizeof(s_scenario_cluster_property), NULL, NULL, NULL)
{
	{ _field_short_block_index, "type^", &structure_bsp_weather_palette_block },
	FIELD_PAD(2),
	FIELD_TERMINATOR
};

TAG_BLOCK(scenario_cluster_atmospheric_fog_properties_block, MAXIMUM_CLUSTERS_PER_STRUCTURE, sizeof(s_scenario_cluster_property), NULL, NULL, NULL)
{
	{ _field_short_block_index, "type^", &scenario_atmospheric_fog_palette },
	FIELD_PAD(2),
	FIELD_TERMINATOR
};

TAG_BLOCK(scenario_cluster_points_block, MAXIMUM_CLUSTERS_PER_STRUCTURE, sizeof(real_point3d), NULL, NULL, NULL)
{
	{ _field_real_point3d, "centroid*" },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(scenario_cluster_data_block, MAXIMUM_STRUCTURE_BSPS_PER_SCENARIO, sizeof(s_scenario_cluster_data), NULL, NULL, NULL)
{
	{ _field_tag_reference, "bsp*", &scenario_structure_bsp_reference_structure_bsp_reference },
	{ _field_block, "background sounds*", &scenario_cluster_background_sounds_block },
	{ _field_block, "sound environments*", &scenario_cluster_sound_environments_block },
	{ _field_long_integer, "bsp checksum*" },
	{ _field_block, "cluster centroids*", &scenario_cluster_points_block },
	{ _field_block, "weather properties*", &scenario_cluster_weather_properties_block },
	{ _field_block, "atmospheric fog properties*", &scenario_cluster_atmospheric_fog_properties_block },
	FIELD_TERMINATOR
};

TAG_FLAGS(static_spawn_zone_data_relevant_team_flags, 9)
{
	"Alpha team",
	"Bravo team",
	"Charlie team",
	"Delta team",
	"Echo team",
	"Foxtrot team",
	"Golf team",
	"Hotel team",
	"Neutral"
};

TAG_FLAGS(static_spawn_zone_data_relevant_games_flags, 8)
{
	"all slayer",
	"all oddball",
	"all king",
	"all ctf",
	"all race",
	"all headhunter",
	"all juggernaut",
	"all territories"
};

class c_spawn_zone_block_filter : public c_editor_block_filter
{
public:
	virtual long get_value_count()
	{
		return static_spawn_zone_data_relevant_games_flags.count;
	}

	virtual long get_value(long index)
	{
		return index;
	}

	virtual void get_value_name(long index, wchar_t *name, unsigned long name_size)
	{
		if (IN_RANGE(index, 0, static_spawn_zone_data_relevant_games_flags.count - 1) && static_spawn_zone_data_relevant_games_flags.strings[index])
		{
			csstrnzcpy(name, c_string_resource(static_spawn_zone_data_relevant_games_flags.strings[index]).c_str(), name_size);
		}
		else
		{
			csstrnzcpy(name, c_string_resource(557).c_str(), name_size);
		}
	}

	virtual bool element_has_value(void const *element, long value)
	{
		s_static_spawn_zone const *spawn_zone = (s_static_spawn_zone const *)element;

		bool result = TEST_FLAG(spawn_zone->data.relevant_games, value);

		return result;
	}

	virtual void element_set_value(void *element, long value)
	{
		s_static_spawn_zone *spawn_zone = (s_static_spawn_zone *)element;

		SET_FLAG(spawn_zone->data.relevant_games, value, true);
	}
};

static c_spawn_zone_block_filter static_spawn_zone_relevant_games_filter;

TAG_ENUM(dynamic_spawn_zone_overload_type_enum, 12)
{
	"enemy",
	"friend",
	"enemy vehicle",
	"friendly vehicle",
	"empty vehicle",
	"oddball inclusion",
	"oddball exclusion",
	"hill inclusion",
	"hill exclusion",
	"last race flag",
	"dead ally",
	"controlled territory"
};

TAG_FLAGS(static_spawn_zone_data_flags, 4)
{
	"disabled if flag home",
	"disabled if flag away",
	"disabled if bomb home",
	"disabled if bomb away"
};

TAG_BLOCK(dynamic_spawn_zone_overload_block, k_maximum_number_of_dynamic_spawn_zones, sizeof(struct s_dynamic_spawn_zone_overload), NULL, NULL, NULL)
{
	{ _field_enum, "overload type", &dynamic_spawn_zone_overload_type_enum },
	FIELD_PAD(2),
	{ _field_real, "inner radius" },
	{ _field_real, "outer radius" },
	{ _field_real, "weight" },
	FIELD_TERMINATOR
};

TAG_STRUCT_HEADERLESS(static, static_spawn_zone_data_struct, 'sszd', "", 0xC, sizeof(s_static_spawn_zone_data))
{
	{ _field_string_id, "name" },
	{ _field_long_flags, "relevant team", &static_spawn_zone_data_relevant_team_flags },
	FIELD_CUSTOM('filx'),
	{ _field_long_flags, "relevant games", &static_spawn_zone_data_relevant_games_flags },
	{ _field_long_flags, "flags", &static_spawn_zone_data_flags },
	FIELD_TERMINATOR
};

TAG_BLOCK(static_spawn_zone_block, MAXIMUM_STATIC_SPAWN_ZONES_PER_SCENARIO, sizeof(struct s_static_spawn_zone), NULL, NULL, NULL)
{
	{ _field_custom, NULL, &static_spawn_zone_relevant_games_filter, 'cflt' },
	FIELD_EXPLANATION("static spawn zones", 
		"lower and upper height can be left at zero, in which case they\n"
		"use the defaults.  leaving relevant teams empty means all teams,\n"
		"leaving all games empty means all games"),
	{ _field_struct, "data", &static_spawn_zone_data_struct },
	{ _field_real_point3d, "position" },
	{ _field_real, "lower height" },
	{ _field_real, "upper height" },
	{ _field_real, "inner radius" },
	{ _field_real, "outer radius" },
	{ _field_real, "weight" },
	FIELD_TERMINATOR
};

TAG_BLOCK(scenario_spawn_data_block, 1, sizeof(struct s_scenario_spawn_data), NULL, NULL, NULL)
{
	FIELD_EXPLANATION("dynamic spawn", "non-zero values here overload what appears in multiplayer_globals"),
	{ _field_real, "dynamic spawn lower height" },
	{ _field_real, "dynamic spawn upper height" },
	{ _field_real, "game object reset height" },
	FIELD_PAD(60),
	{ _field_block, "dynamic spawn overloads", &dynamic_spawn_zone_overload_block },
	{ _field_block, "static respawn zones", &static_spawn_zone_block },
	{ _field_block, "static initial spawn zones", &static_spawn_zone_block },
	FIELD_TERMINATOR
};

static TAG_REFERENCE_DEFINITION(scenario_decorator_set_palette_entry_decorator_set_reference, DECORATOR_SET_DEFINITION_TAG);

GLOBAL_TAG_BLOCK(scenario_decorator_set_palette_entry_block, c_decorator_set_definition::k_maximum_decorator_sets_per_scenario, sizeof(s_scenario_decorator_palette_entry), NULL, NULL, NULL)
{
	{ _field_tag_reference, "decorator set^", &scenario_decorator_set_palette_entry_decorator_set_reference },
	FIELD_TERMINATOR
};

TAG_BLOCK(scenario_spherical_harmonic_lighting_point, k_maximum_structure_bsp_spherical_harmonic_lighting_points, sizeof(real_point3d), NULL, NULL, NULL)
{
	{ _field_real_point3d, "position" },
	FIELD_TERMINATOR
};

static TAG_DATA_DEFINITION(old_unused_mopp_code_data, 0, 4, k_maximum_mopp_code_size, mopp_code_data_byte_swap, NULL);

TAG_BLOCK(old_unused_object_identifiers_block, k_maximum_objects_per_map, sizeof(c_object_identifier), NULL, NULL, NULL)
{
	{ _field_struct, "object id", &scenario_object_id_struct },
	FIELD_TERMINATOR
};

TAG_BLOCK(old_unused_strucure_physics_block, MAXIMUM_STRUCTURE_BSPS_PER_SCENARIO, sizeof(s_here_but_for_the_grace_of_god_go_this_poor_soul), NULL, NULL, NULL)
{
	{ _field_data, "*mopp code", &old_unused_mopp_code_data },
	{ _field_block, "*evironment object identifiers", &old_unused_object_identifiers_block },
	FIELD_PAD(4),
	{ _field_real_point3d, "mopp bounds min*" },
	{ _field_real_point3d, "mopp bounds max*" },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(scenario_structure_bsp_spherical_harmonic_lighting_block, MAXIMUM_STRUCTURE_BSPS_PER_SCENARIO, sizeof(s_scenario_structure_bsp_spherical_harmonic_lighting), NULL, NULL, NULL)
{
	{ _field_tag_reference, "bsp*", &scenario_structure_bsp_reference_structure_bsp_reference },
	{ _field_block, "lighting points", &scenario_spherical_harmonic_lighting_point },
	FIELD_TERMINATOR
};

TAG_BLOCK(scenario_level_data_block, 1, sizeof(s_scenario_level_data), NULL, format_scenario_level_data, NULL)
{
	{ _field_tag_reference, "level_strings", &global_multilingual_unicode_string_list_reference },
	{ _field_block, "campaign level data", &global_ui_campaign_level_block },
	{ _field_block, "multiplayer level data", &global_ui_multiplayer_level_block },
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(scenario_interpolator_block, "interpolators", k_maximum_interpolators_per_scenario, sizeof(s_scenario_interpolator), NULL, NULL, NULL)
{
	{ _field_string_id, "name^" },
	{ _field_string_id, "accelerator name:interpolator" },
	{ _field_string_id, "multiplier name:interpolator" },
	{ _field_struct, "function", &scalar_function_struct },
	FIELD_SKIP(2),
	FIELD_SKIP(2),
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK_NAMED(scenario_screen_effect_reference_block, "screen effect reference", k_maximum_screen_effect_references_per_scenario, sizeof(s_scenario_screen_effect_reference), NULL, NULL, NULL)
{
	FIELD_PAD(16),
	{ _field_tag_reference, "screen effect", &scenario_screen_effect_reference_screen_effect_reference },
	{ _field_string_id, "primary input:interpolator" },
	{ _field_string_id, "secondary input:interpolator" },
	FIELD_SKIP(2),
	FIELD_SKIP(2),
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(scenario_simulation_definition_table_block, "simulation definition table element", k_maximum_simulation_definition_table_elements_per_scenario, sizeof(s_scenario_simulation_definition_table_element), NULL, NULL, NULL)
{
	FIELD_SKIP(4),
	FIELD_TERMINATOR
};

static tag_field scenario_tags_v1[] =
{
	{ _field_tag_reference, "DON'T USE", &scenario_structure_bsp_reference_structure_bsp_reference },
	{ _field_tag_reference, "WON'T USE", &scenario_structure_bsp_reference_structure_bsp_reference },
	{ _field_tag_reference, "CAN'T USE#set me!! me!!!  i do something cool!!!  you'll be happy forever if there this tag reference is filled in!  don't believe the lies!!! LIESSSS!!!!!!!!  YESS, MY PRECIOUSSSSS, LIESSSS...", &scenario_sky_reference_definition },
	{ _field_block, "skies", &scenario_sky_reference_block },
	{ _field_enum, "type", &scenario_type_enum },
	{ _field_word_flags, "flags", &scenario_flags },
	{ _field_block, "@child scenarios", &scenario_child_scenario_block },
	{ _field_angle, "local north" },
	FIELD_PAD(20),
	FIELD_PAD(136),
	{ _field_block, "predicted resources*", &predicted_resource_block },
	{ _field_block, "functions", &scenario_function_block },
	{ _field_data, "editor scenario data", &editor_scenario_data_definition },
	{ _field_block, "comments", &editor_comment_block },
	{ _field_block, "*", &dont_use_me_scenario_environment_object_block },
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
	{ _field_block, "netgame flags", &scenario_netpoints_block },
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
	{ _field_data, "script syntax data", &hs_syntax_data_definition },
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
	{ _field_tag_reference, "custom object names", &global_multilingual_unicode_string_list_reference },
	{ _field_tag_reference, "ingame help text", &global_multilingual_unicode_string_list_reference },
	{ _field_tag_reference, "hud messages", &scenario_hud_messages_reference },
	{ _field_block, "structure bsps", &scenario_structure_bsp_reference_block },
	FIELD_TERMINATOR
};

/* Names of fields are numbers of string resources in 2007. The numbers come from the table in the program, the comments have the texts of 2004. */
#define FIELD_NAME(string_number) ((char const *)(string_number))

static tag_field scenario_tags_v2[] =
{
	{ _field_tag_reference, FIELD_NAME(407) /* DON'T USE */, &scenario_structure_bsp_reference_structure_bsp_reference },
	{ _field_block, FIELD_NAME(410) /* skies */, &scenario_sky_reference_block },
	{ _field_enum, FIELD_NAME(217) /* type */, &scenario_type_enum },
	{ _field_word_flags, FIELD_NAME(95) /* flags */, &scenario_flags },
	{ _field_block, FIELD_NAME(411) /* @child scenarios */, &scenario_child_scenario_block },
	{ _field_angle, FIELD_NAME(412) /* local north */ },
	{ _field_block, FIELD_NAME(413) /* predicted resources* */, &predicted_resource_block },
	{ _field_block, FIELD_NAME(414) /* functions */, &scenario_function_block },
	{ _field_data, FIELD_NAME(415) /* editor scenario data */, &editor_scenario_data_definition },
	{ _field_block, FIELD_NAME(416) /* comments */, &editor_comment_block },
	{ _field_block, FIELD_NAME(417) /* * */, &dont_use_me_scenario_environment_object_block },
	{ _field_block, FIELD_NAME(418) /* object names* */, &scenario_object_names_block, 'sort' },
	{ _field_block, FIELD_NAME(419) /* scenery */, &scenario_scenery_block },
	{ _field_block, FIELD_NAME(420) /* scenery palette */, &scenario_scenery_palette_block, 'sort' },
	{ _field_block, FIELD_NAME(421) /* bipeds */, &scenario_biped_block },
	{ _field_block, FIELD_NAME(422) /* biped palette */, &scenario_biped_palette_block, 'sort' },
	{ _field_block, FIELD_NAME(423) /* vehicles */, &scenario_vehicle_block },
	{ _field_block, FIELD_NAME(424) /* vehicle palette */, &scenario_vehicle_palette_block, 'sort' },
	{ _field_block, FIELD_NAME(425) /* equipment */, &scenario_equipment_block },
	{ _field_block, FIELD_NAME(426) /* equipment palette */, &scenario_equipment_palette_block, 'sort' },
	{ _field_block, FIELD_NAME(427) /* weapons */, &scenario_weapon_block },
	{ _field_block, FIELD_NAME(428) /* weapon palette */, &scenario_weapon_palette_block, 'sort' },
	{ _field_block, FIELD_NAME(429) /* device groups */, &device_group_block, 'sort' },
	{ _field_block, FIELD_NAME(430) /* machines */, &scenario_machine_block },
	{ _field_block, FIELD_NAME(431) /* machine palette */, &scenario_machine_palette_block, 'sort' },
	{ _field_block, FIELD_NAME(432) /* controls */, &scenario_control_block },
	{ _field_block, FIELD_NAME(433) /* control palette */, &scenario_control_palette_block, 'sort' },
	{ _field_block, FIELD_NAME(434) /* light fixtures */, &scenario_light_fixture_block },
	{ _field_block, FIELD_NAME(435) /* light fixtures palette */, &scenario_light_fixture_palette_block, 'sort' },
	{ _field_block, FIELD_NAME(436) /* sound scenery */, &scenario_sound_scenery_block },
	{ _field_block, FIELD_NAME(437) /* sound scenery palette */, &scenario_sound_scenery_palette_block, 'sort' },
	{ _field_block, FIELD_NAME(438) /* light volumes */, &scenario_light_block },
	{ _field_block, FIELD_NAME(439) /* light volumes palette */, &scenario_light_palette_block, 'sort' },
	{ _field_block, FIELD_NAME(440) /* player starting profile */, &scenario_profiles_block },
	{ _field_block, FIELD_NAME(441) /* player starting locations */, &scenario_players_block },
	{ _field_block, FIELD_NAME(442) /* trigger volumes */, &scenario_trigger_volume_block },
	{ _field_block, FIELD_NAME(443) /* recorded animations */, &recorded_animation_block },
	{ _field_block, FIELD_NAME(444) /* netgame flags */, &scenario_netpoints_block },
	{ _field_block, FIELD_NAME(445) /* netgame equipment */, &scenario_netgame_equipment_block },
	{ _field_block, FIELD_NAME(446) /* starting equipment */, &scenario_starting_equipment_block },
	{ _field_block, FIELD_NAME(447) /* bsp switch trigger volumes */, &scenario_bsp_switch_trigger_volume_block },
	{ _field_block, FIELD_NAME(448) /* decals */, &scenario_decals_block },
	{ _field_block, FIELD_NAME(449) /* decal palette */, &scenario_decal_palette_block, 'sort' },
	{ _field_block, FIELD_NAME(450) /* detail object collection palette */, &scenario_detail_object_collection_palette_block },
	{ _field_block, FIELD_NAME(451) /* style pallette */, &style_palette_block, 'sort' },
	{ _field_block, FIELD_NAME(452) /* squad groups */, &squad_groups_block },
	{ _field_block, FIELD_NAME(453) /* squads */, &squads_block },
	{ _field_block, FIELD_NAME(454) /* zones */, &zone_block },
	{ _field_block, FIELD_NAME(476) /* mission scenes */, &ai_scene_block },
	{ _field_block, FIELD_NAME(456) /* character palette */, &character_palette_block, 'sort' },
	{ _field_block, FIELD_NAME(457) /* ai pathfinding data */, &pathfinding_data_block },
	{ _field_block, FIELD_NAME(458) /* ai animation references */, &ai_animation_reference_block },
	{ _field_block, FIELD_NAME(459) /* ai script references */, &ai_script_reference_block },
	{ _field_block, FIELD_NAME(460) /* ai recording references */, &ai_recording_reference_block },
	{ _field_block, FIELD_NAME(461) /* ai conversations */, &ai_conversation_block },
	{ _field_data, FIELD_NAME(462) /* script syntax data */, &hs_syntax_data_definition },
	{ _field_data, FIELD_NAME(463) /* script string data */, &hs_string_data_definition },
	{ _field_block, FIELD_NAME(464) /* scripts* */, &hs_scripts_block },
	{ _field_block, FIELD_NAME(465) /* globals* */, &hs_globals_block },
	{ _field_block, FIELD_NAME(466) /* references* */, &hs_references_block },
	{ _field_block, FIELD_NAME(467) /* source files* */, &hs_source_files_block },
	{ _field_block, FIELD_NAME(468) /* scripting data */, &cs_script_data_block },
	{ _field_block, FIELD_NAME(469) /* cutscene flags */, &scenario_cutscene_flag_block },
	{ _field_block, FIELD_NAME(470) /* cutscene camera points */, &scenario_cutscene_camera_point_block },
	{ _field_block, FIELD_NAME(471) /* cutscene titles */, &scenario_cutscene_title_block },
	{ _field_tag_reference, FIELD_NAME(472) /* custom object names */, &global_multilingual_unicode_string_list_reference },
	{ _field_tag_reference, FIELD_NAME(477) /* chapter title text */, &global_multilingual_unicode_string_list_reference },
	{ _field_tag_reference, FIELD_NAME(474) /* hud messages */, &scenario_hud_messages_reference },
	{ _field_block, FIELD_NAME(475) /* structure bsps */, &scenario_structure_bsp_reference_block },
	{ _field_block, FIELD_NAME(478) /* scenario resources */, &scenario_resources_block },
	{ _field_block, FIELD_NAME(478) /* scenario resources */, &old_unused_strucure_physics_block },
	{ _field_block, FIELD_NAME(479), &hs_unit_seat_block },
	{ _field_block, FIELD_NAME(480) /* scenario kill triggers */, &scenario_kill_trigger_volumes_block },
	{ _field_block, FIELD_NAME(481) /* hs syntax datums* */, &syntax_datum_block },
	{ _field_block, FIELD_NAME(482) /* Orders */, &orders_block },
	{ _field_block, FIELD_NAME(483) /* Triggers */, &triggers_block },
	{ _field_block, FIELD_NAME(484) /* background sound palette */, &structure_bsp_background_sound_palette_block, 'sort' },
	{ _field_block, FIELD_NAME(485) /* sound environment palette */, &structure_bsp_sound_environment_palette_block, 'sort' },
	{ _field_block, FIELD_NAME(486) /* weather palette */, &structure_bsp_weather_palette_block, 'sort' },
	{ _field_block, FIELD_NAME(87), &g_null_block },
	{ _field_block, FIELD_NAME(87), &g_null_block },
	{ _field_block, FIELD_NAME(87), &g_null_block },
	{ _field_block, FIELD_NAME(87), &g_null_block },
	{ _field_block, FIELD_NAME(87), &g_null_block },
	{ _field_block, FIELD_NAME(487) /* scenario cluster data */, &scenario_cluster_data_block },
	{ _field_array_start, FIELD_NAME(539) /* object_salts* */, (void *)k_maximum_scenario_object_types },
	{ _field_long_integer, FIELD_NAME(87) },
	FIELD_ARRAY_END,
	{ _field_block, FIELD_NAME(488) /* spawn data */, &scenario_spawn_data_block },
	{ _field_tag_reference, FIELD_NAME(489) /* sound effect collection */, &sound_globals_sound_effects_reference },
	{ _field_block, FIELD_NAME(490) /* crates */, &scenario_crate_block },
	{ _field_block, FIELD_NAME(491) /* crate palette */, &scenario_crate_palette_block, 'sort' },
	{ _field_explanation, FIELD_NAME(492) /* Global lighting override */, FIELD_NAME(87) },
	{ _field_tag_reference, FIELD_NAME(493) /* global lighting */, &global_lighting_variables_reference },
	{ _field_explanation, FIELD_NAME(494) /* WARNING */, FIELD_NAME(495) /* Editing fog palette data will not behave as expected with split scenarios */ },
	{ _field_block, FIELD_NAME(496) /* atmospheric fog palette */, &scenario_atmospheric_fog_palette, 'sort' },
	{ _field_block, FIELD_NAME(497) /* planar fog palette */, &scenario_planar_fog_palette },
	{ _field_block, FIELD_NAME(498) /* flocks */, &flock_definition_block },
	{ _field_tag_reference, FIELD_NAME(499) /* subtitles */, &global_multilingual_unicode_string_list_reference },
	{ _field_block, FIELD_NAME(500) /* decorators */, &decorator_placement_definition_block },
	{ _field_block, FIELD_NAME(501) /* creatures */, &scenario_creature_block },
	{ _field_block, FIELD_NAME(502) /* creature palette */, &scenario_creature_palette_block, 'sort' },
	{ _field_block, FIELD_NAME(503) /* decorator palette */, &scenario_decorator_set_palette_entry_block },
	{ _field_block, FIELD_NAME(504), &scenario_bsp_switch_transition_volume_block },
	{ _field_block, FIELD_NAME(505) /* structure bsp lighting */, &scenario_structure_bsp_spherical_harmonic_lighting_block },
	{ _field_block, FIELD_NAME(506), &g_scenario_editor_folder_block },
	{ _field_block, FIELD_NAME(507) /* level data */, &scenario_level_data_block },
	{ _field_tag_reference, FIELD_NAME(508) /* game engine strings */, &global_multilingual_unicode_string_list_reference },
	FIELD_PAD(8),
	{ _field_block, FIELD_NAME(509) /* mission dialogue */, &ai_scenario_mission_dialogue_block },
	{ _field_tag_reference, FIELD_NAME(510) /* objectives */, &global_multilingual_unicode_string_list_reference },
	{ _field_block, FIELD_NAME(511) /* interpolators */, &scenario_interpolator_block },
	{ _field_block, FIELD_NAME(512) /* shared references */, &hs_references_block },
	{ _field_block, FIELD_NAME(513) /* screen effect references */, &scenario_screen_effect_reference_block },
	{ _field_block, FIELD_NAME(514) /* simulation definition table */, &scenario_simulation_definition_table_block },
	FIELD_TERMINATOR
};

static tag_field_set scenario_block_field_sets[] =
{
	TAG_FIELD_SET(scenario_tags_v1, 0, load_old_scenario, sizeof(struct scenario_v1)),
	TAG_FIELD_SET(scenario_tags_v2, 0, load_old_scenario_v2, sizeof(struct scenario)),
	TAG_FIELD_SET(scenario_tags_v2, 0, NULL, sizeof(struct scenario))
};

static TAG_BLOCK_WITH_FIELD_SETS(scenario_block, "scenario", 1, scenario_block_field_sets, scenario_block_postprocess, NULL, NULL, NULL);

TAG_GROUP_WITH_BLOCK(scenario, SCENARIO_GROUP_TAG, 2, FLAG(_tag_group_is_game_critical_bit) | FLAG(_tag_group_is_part_of_scenario_bit), NONE, scenario_postprocess, scenario_block);

/* these are not merged from the child scenarios */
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

/* ---------- private code */

/* the time of its creation and the salt that counts up in the scenario */
inline ENUM_POSTFIX_INCREMENT(e_language)

inline long scenario_object_identifier_build_time(__int64 time)
{
	return (long)((time & k_identifier_time_mask) << k_identifier_time_shift);
}

long scenario_object_identifier_build(__int64 time, long salt)
{
	match_assert(THIS_FILE, 168, IN_RANGE(salt, 0, k_maximum_identifier_salt));

	return scenario_object_identifier_build_time(time) | salt;
}

static bool load_old_netpoint(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	scenario_netpoint_v1 *old_netpoint = (scenario_netpoint_v1 *)old_elements;
	scenario_netpoint *new_netpoint = (scenario_netpoint *)new_elements;

	__try
	{
		new_netpoint->position = old_netpoint->position;
	}
	__except (GetExceptionCode() >= EXCEPTION_FLT_DENORMAL_OPERAND && GetExceptionCode() <= EXCEPTION_FLT_UNDERFLOW)
	{
		_clearfp();
		return false;
	}

	__try
	{
		new_netpoint->facing = old_netpoint->facing;
	}
	__except (GetExceptionCode() >= EXCEPTION_FLT_DENORMAL_OPERAND && GetExceptionCode() <= EXCEPTION_FLT_UNDERFLOW)
	{
		_clearfp();
		return false;
	}

	new_netpoint->spawn_object_name = old_netpoint->spawn_marker_name;
	new_netpoint->spawn_marker_name = old_netpoint->spawn_marker_name;
	new_netpoint->flags = 0;
	new_netpoint->identifier = 0;

	switch (old_netpoint->type)
	{
	case _old_netpoint_type_ctf_flag:
		new_netpoint->type = _netpoint_type_ctf_flag_spawn;
		new_netpoint->team_index = old_netpoint->team_index;
		break;
	case _old_netpoint_type_assault_bomb:
		new_netpoint->type = _netpoint_type_assault_bomb_spawn;
		new_netpoint->team_index = old_netpoint->team_index;
		break;
	case _old_netpoint_type_oddball_ball_spawn:
		new_netpoint->type = _netpoint_type_oddball_spawn;
		new_netpoint->identifier = 0;
		new_netpoint->team_index = _netpoint_team_neutral;
		break;
	case _old_netpoint_type_race_track:
		new_netpoint->type = _netpoint_type_race_checkpoint;
		new_netpoint->identifier = old_netpoint->team_index;
		new_netpoint->team_index = _netpoint_team_neutral;
		break;
	case _old_netpoint_type_headhunter_bin:
		new_netpoint->type = _netpoint_type_headhunter_bin;
		new_netpoint->team_index = old_netpoint->team_index;
		break;
	case _old_netpoint_type_teleporter_source:
		new_netpoint->type = _netpoint_type_teleporter_source;
		new_netpoint->identifier = old_netpoint->team_index;
		new_netpoint->team_index = _netpoint_team_neutral;
		break;
	case _old_netpoint_type_teleporter_destination:
		new_netpoint->type = _netpoint_type_teleporter_destination;
		new_netpoint->identifier = old_netpoint->team_index;
		new_netpoint->team_index = _netpoint_team_neutral;
		break;
	case _old_netpoint_type_hill:
		new_netpoint->type = _netpoint_type_hill_first;
		new_netpoint->identifier = old_netpoint->team_index;
		new_netpoint->team_index = _netpoint_team_neutral;
		break;
	case _old_netpoint_type_territories:
		new_netpoint->type = _netpoint_type_territories;
		new_netpoint->identifier = old_netpoint->team_index;
		new_netpoint->team_index = _netpoint_team_neutral;
		break;
	case _old_netpoint_type_ctf_vehicle:
	case _old_netpoint_type_race_vehicle:
		new_netpoint->type = _netpoint_type_unused;
		break;
	}

	return true;
}

static bool load_old_trigger_volume(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	scenario_trigger_volume_v0 *old_volume = (scenario_trigger_volume_v0 *)old_elements;
	scenario_trigger_volume *new_volume = (scenario_trigger_volume *)new_elements;
	bool success = true;

	match_assert(THIS_FILE, 1505, version==0);
	match_assert(THIS_FILE, 1506, old_fields==scenario_trigger_volume_fields_v0);
	match_assert(THIS_FILE, 1507, old_count==1);
	match_assert(THIS_FILE, 1508, old_element_size==sizeof(scenario_trigger_volume_v0));
	match_assert(THIS_FILE, 1509, new_fields==scenario_trigger_volume_fields);
	match_assert(THIS_FILE, 1510, new_count==1);
	match_assert(THIS_FILE, 1511, new_element_size==sizeof(scenario_trigger_volume));

	new_volume->name = string_id_new(old_volume->name);
	new_volume->object_name_index = NONE;
	new_volume->runtime_node_index = NONE;
	new_volume->node_name = _string_id_empty_string;

	if (old_volume->type == 0)
	{
		__try
		{
			new_volume->forward = *global_forward3d;
		}
		__except (GetExceptionCode() >= EXCEPTION_FLT_DENORMAL_OPERAND && GetExceptionCode() <= EXCEPTION_FLT_UNDERFLOW)
		{
			_clearfp();
			return false;
		}

		__try
		{
			new_volume->up = *global_up3d;
		}
		__except (GetExceptionCode() >= EXCEPTION_FLT_DENORMAL_OPERAND && GetExceptionCode() <= EXCEPTION_FLT_UNDERFLOW)
		{
			_clearfp();
			return false;
		}

		__try
		{
			set_real_point3d(&new_volume->position, old_volume->bounds.x0, old_volume->bounds.y0, old_volume->bounds.z0);
		}
		__except (GetExceptionCode() >= EXCEPTION_FLT_DENORMAL_OPERAND && GetExceptionCode() <= EXCEPTION_FLT_UNDERFLOW)
		{
			_clearfp();
			return false;
		}

		__try
		{
			set_real_vector3d(&new_volume->extents, old_volume->bounds.x1 - old_volume->bounds.x0, old_volume->bounds.y1 - old_volume->bounds.y0, old_volume->bounds.z1 - old_volume->bounds.z0);
		}
		__except (GetExceptionCode() >= EXCEPTION_FLT_DENORMAL_OPERAND && GetExceptionCode() <= EXCEPTION_FLT_UNDERFLOW)
		{
			_clearfp();
			return false;
		}
	}
	else
	{
		__try
		{
			new_volume->forward = old_volume->forward;
		}
		__except (GetExceptionCode() >= EXCEPTION_FLT_DENORMAL_OPERAND && GetExceptionCode() <= EXCEPTION_FLT_UNDERFLOW)
		{
			_clearfp();
			return false;
		}

		__try
		{
			new_volume->up = old_volume->up;
		}
		__except (GetExceptionCode() >= EXCEPTION_FLT_DENORMAL_OPERAND && GetExceptionCode() <= EXCEPTION_FLT_UNDERFLOW)
		{
			_clearfp();
			return false;
		}

		__try
		{
			new_volume->position = old_volume->box.position;
		}
		__except (GetExceptionCode() >= EXCEPTION_FLT_DENORMAL_OPERAND && GetExceptionCode() <= EXCEPTION_FLT_UNDERFLOW)
		{
			_clearfp();
			return false;
		}

		__try
		{
			new_volume->extents = old_volume->box.extents;
		}
		__except (GetExceptionCode() >= EXCEPTION_FLT_DENORMAL_OPERAND && GetExceptionCode() <= EXCEPTION_FLT_UNDERFLOW)
		{
			_clearfp();
			return false;
		}
	}

	__try
	{
		new_volume->runtime_radius = 0.0f;
	}
	__except (GetExceptionCode() >= EXCEPTION_FLT_DENORMAL_OPERAND && GetExceptionCode() <= EXCEPTION_FLT_UNDERFLOW)
	{
		_clearfp();
		return false;
	}

	return success;
}

static bool trigger_volume_postprocess(long tag_index, void *element, bool for_editing)
{
	bool success = true;
	scenario_trigger_volume *volume = (scenario_trigger_volume *)element;
	real a;
	real b;
	real c;
	real d;

	a = b = c = d = 0.0f;

	__try
	{
		a = volume->extents.i * volume->extents.i;
	}
	__except (GetExceptionCode() >= EXCEPTION_FLT_DENORMAL_OPERAND && GetExceptionCode() <= EXCEPTION_FLT_UNDERFLOW)
	{
		_clearfp();
		success = false;
	}

	__try
	{
		b = volume->extents.j * volume->extents.j;
	}
	__except (GetExceptionCode() >= EXCEPTION_FLT_DENORMAL_OPERAND && GetExceptionCode() <= EXCEPTION_FLT_UNDERFLOW)
	{
		_clearfp();
		success = false;
	}

	__try
	{
		c = volume->extents.k * volume->extents.k;
	}
	__except (GetExceptionCode() >= EXCEPTION_FLT_DENORMAL_OPERAND && GetExceptionCode() <= EXCEPTION_FLT_UNDERFLOW)
	{
		_clearfp();
		success = false;
	}

	__try
	{
		d = a + b + c;
	}
	__except (GetExceptionCode() >= EXCEPTION_FLT_DENORMAL_OPERAND && GetExceptionCode() <= EXCEPTION_FLT_UNDERFLOW)
	{
		_clearfp();
		success = false;
	}

	if (!success)
	{
		return false;
	}

	__try
	{
		volume->runtime_radius = magnitude3d(&volume->extents) * 0.5f;
	}
	__except (GetExceptionCode() >= EXCEPTION_FLT_DENORMAL_OPERAND && GetExceptionCode() <= EXCEPTION_FLT_UNDERFLOW)
	{
		_clearfp();
		success = false;
	}

	return success;
}

static bool load_old_scenario_structure_bsp_reference(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	long index;

	match_assert(THIS_FILE, 1893, old_count==new_count);

	if (version != 0)
	{
		match_halt(THIS_FILE, 1898);
		return false;
	}

	if (old_element_size != sizeof(scenario_structure_bsp_reference_v1))
	{
		match_halt(THIS_FILE, 1905);
		return false;
	}

	if (new_element_size != sizeof(scenario_structure_bsp_reference))
	{
		match_halt(THIS_FILE, 1912);
		return false;
	}

	for (index = 0; index < new_count; index++)
	{
		scenario_structure_bsp_reference_v1 *old_reference = &((scenario_structure_bsp_reference_v1 *)old_elements)[index];
		scenario_structure_bsp_reference *new_reference = &((scenario_structure_bsp_reference *)new_elements)[index];

		reassign_tag_reference_and_memory(&new_reference->structure_bsp, &old_reference->structure_bsp);
	}

	return true;
}

static wchar_t *format_scenario_level_data(long tag_index, tag_block *block, long element_index, wchar_t *string, long string_size)
{
	tag_block *level_data_block = block;

	csstrnzcpy(string, L"\0", string_size);

	return string;
}

static bool load_old_scenario(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	match_assert(THIS_FILE, 3707, old_count==new_count);
	match_assert(THIS_FILE, 3708, old_count==1);

	if (version != 0)
	{
		match_halt(THIS_FILE, 3713);
		return false;
	}

	if (old_element_size != sizeof(scenario_v1))
	{
		match_halt(THIS_FILE, 3720);
		return false;
	}

	if (new_element_size != sizeof(scenario))
	{
		match_halt(THIS_FILE, 3727);
		return false;
	}

	scenario_v1 *old_scenario = (scenario_v1 *)old_elements;
	scenario *new_scenario = (scenario *)new_elements;

	destroy_tag_reference(&old_scenario->unused_references[1]);
	destroy_tag_reference(&old_scenario->unused_references[2]);

#define COPY_BLOCK(name) csmemcpy(&new_scenario->name, &old_scenario->name, sizeof(new_scenario->name))

	reassign_tag_reference_and_memory(&new_scenario->old_structure_bsp_reference, &old_scenario->unused_references[0]);
	COPY_BLOCK(sky_references);
	new_scenario->type = (e_scenario_type)old_scenario->type;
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

static bool load_old_scenario_v2(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	match_assert(THIS_FILE, 3852, old_count==new_count);
	match_assert(THIS_FILE, 3853, old_count==1);

	if (version != 1)
	{
		match_halt(THIS_FILE, 3858);
		return false;
	}

	if (old_element_size != sizeof(scenario))
	{
		match_halt(THIS_FILE, 3865);
		return false;
	}

	if (new_element_size != sizeof(scenario))
	{
		match_halt(THIS_FILE, 3872);
		return false;
	}

	scenario *old_scenario = (scenario *)old_elements;
	scenario *new_scenario = (scenario *)new_elements;

	csmemcpy(new_scenario, old_scenario, sizeof(scenario));

	return true;
}

/* the names of the trigger volumes say what they do: bsp<source>,<destination> or trans<source>,<destination> or kill... */
void scenario_build_bsp_switch_triggers(long tag_index, bool for_editing)
{
	char const *bsp_switch_prefix = "bsp";
	char const *transition_prefix = "trans";
	char const separator_character = ',';
	char const *source_suffix = "source";
	char const *offset_suffix = "offset";
	char const *safe_suffix = "safe";
	char const *garage_suffix = "garage";
	char const *kill_trigger_prefix = "kill";
	scenario *scenario = (struct scenario *)tag_get(SCENARIO_GROUP_TAG, tag_index);

	tag_block_delete_all_elements(&scenario->bsp_switch_trigger_volumes);
	tag_block_delete_all_elements(&scenario->bsp_switch_transition_volumes);
	tag_block_delete_all_elements(&scenario->kill_trigger_volumes);

	if (!for_editing)
	{
		for (long trigger_volume_index = 0; trigger_volume_index < scenario->trigger_volumes.count; trigger_volume_index++)
		{
			scenario_trigger_volume *trigger_volume = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3923, scenario)->trigger_volumes, trigger_volume_index, scenario_trigger_volume);
			char const *trigger_name = string_id_get_string_const(trigger_volume->name);
			bool is_bsp_switch = csstrnicmp(trigger_name, bsp_switch_prefix, strlen_debug(bsp_switch_prefix)) == 0;
			bool is_transition = csstrnicmp(trigger_name, transition_prefix, strlen_debug(bsp_switch_prefix)) == 0;
			bool is_kill_trigger = csstrnicmp(trigger_name, kill_trigger_prefix, strlen_debug(kill_trigger_prefix)) == 0;
			char const *separator = strchr(trigger_name, separator_character);

			trigger_volume->kill_trigger_volume_index = NONE;

			if (is_kill_trigger)
			{
				long kill_trigger_volume_index = tag_block_add_element(&scenario->kill_trigger_volumes);
				s_scenario_kill_trigger_volume *kill_trigger_volume = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3935, scenario)->kill_trigger_volumes, kill_trigger_volume_index, s_scenario_kill_trigger_volume);

				trigger_volume->kill_trigger_volume_index = (short)kill_trigger_volume_index;
				kill_trigger_volume->trigger_volume_index = (short)trigger_volume_index;
			}
			else if ((is_bsp_switch || is_transition) && separator)
			{
				char scratch_name[32];
				long source_bsp_index;
				long destination_bsp_index;

				csstrnzcpy(scratch_name, trigger_name, sizeof(scratch_name));

				for (unsigned long character_index = 0; character_index < NUMBEROF(scratch_name); character_index++)
				{
					if (scratch_name[character_index] == '_')
					{
						scratch_name[character_index] = ' ';
					}
				}

				char *source_name = NULL;

				if (is_bsp_switch)
				{
					source_name = scratch_name + strlen_debug(bsp_switch_prefix);
				}
				else if (is_transition)
				{
					source_name = scratch_name + strlen_debug(transition_prefix);
				}
				else
				{
					match_unreachable(THIS_FILE, 3969);
				}

				match_assert(THIS_FILE, 3973, separator-trigger_name>0 && separator-trigger_name<NUMBEROF(scratch_name));

				scratch_name[separator - trigger_name] = '\0';
				source_bsp_index = atoi(source_name);
				destination_bsp_index = atoi(separator + 1);

				if (VALID_INDEX(source_bsp_index, scenario->structure_bsp_references.count) &&
					VALID_INDEX(destination_bsp_index, scenario->structure_bsp_references.count) &&
					source_bsp_index != destination_bsp_index)
				{
					if (trigger_volume->object_name_index == NONE)
					{
						if (is_bsp_switch)
						{
							scenario_bsp_switch_trigger_volume *bsp_switch = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3987, scenario)->bsp_switch_trigger_volumes, tag_block_add_element(&scenario->bsp_switch_trigger_volumes), scenario_bsp_switch_trigger_volume);

							bsp_switch->trigger_volume_index = (short)trigger_volume_index;
							bsp_switch->source_bsp_index = (short)source_bsp_index;
							bsp_switch->destination_bsp_index = (short)destination_bsp_index;
							bsp_switch->cutscene_flag_indices[0] = NONE;
							bsp_switch->cutscene_flag_indices[1] = NONE;
							bsp_switch->cutscene_flag_indices[2] = NONE;
							bsp_switch->cutscene_flag_indices[3] = NONE;

							bool report_offset_flags = true;
							bool report_safe_flags = true;
							bool report_garage_flags = true;

							for (long flag_index = 0; flag_index < scenario->cutscene_flags.count; flag_index++)
							{
								scenario_cutscene_flag *flag = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 4005, scenario)->cutscene_flags, flag_index, scenario_cutscene_flag);
								char flag_name[32];

								csstrnzcpy(flag_name, flag->name, sizeof(flag_name));
								string_id_convert_string(flag_name);

								if (csstrnicmp(flag_name, trigger_name, strlen_debug(trigger_name)) == 0)
								{
									if (csstristr(flag_name, source_suffix))
									{
										if (bsp_switch->cutscene_flag_indices[0] == NONE)
										{
											bsp_switch->cutscene_flag_indices[0] = (short)flag_index;
										}
										else if (report_offset_flags)
										{
											error(_error_category_design, _error_silent, c_string_resource(2705).c_str(), c_string_converter(trigger_name).get_wide());
											report_offset_flags = false;
										}
									}
									else if (csstristr(flag_name, offset_suffix))
									{
										if (bsp_switch->cutscene_flag_indices[1] == NONE)
										{
											bsp_switch->cutscene_flag_indices[1] = (short)flag_index;
										}
										else if (report_offset_flags)
										{
											error(_error_category_design, _error_silent, c_string_resource(2706).c_str(), c_string_converter(trigger_name).get_wide());
											report_offset_flags = false;
										}
									}
									else if (csstristr(flag_name, safe_suffix))
									{
										if (bsp_switch->cutscene_flag_indices[2] == NONE)
										{
											bsp_switch->cutscene_flag_indices[2] = (short)flag_index;
										}
										else if (report_safe_flags)
										{
											error(_error_category_design, _error_silent, c_string_resource(2707).c_str(), c_string_converter(trigger_name).get_wide());
											report_safe_flags = false;
										}
									}
									else if (csstristr(flag_name, garage_suffix))
									{
										if (bsp_switch->cutscene_flag_indices[3] == NONE)
										{
											bsp_switch->cutscene_flag_indices[3] = (short)flag_index;
										}
										else if (report_garage_flags)
										{
											error(_error_category_design, _error_silent, c_string_resource(2708).c_str(), c_string_converter(trigger_name).get_wide());
											report_garage_flags = false;
										}
									}
								}
							}
						}

						if (is_transition)
						{
							s_scenario_bsp_switch_transition_volume *transition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 4084, scenario)->bsp_switch_transition_volumes, tag_block_add_element(&scenario->bsp_switch_transition_volumes), s_scenario_bsp_switch_transition_volume);

							transition->bsp_index_key = object_placement_bsp_index_key_from_bsp_indices(source_bsp_index, destination_bsp_index);
							transition->trigger_volume_index = (short)trigger_volume_index;
						}
					}
					else
					{
						error(_error_category_design, _error_silent, c_string_resource(2709).c_str(), c_string_converter(trigger_name).get_wide());
					}
				}
				else
				{
					error(_error_category_design, _error_silent, c_string_resource(2710).c_str(), c_string_converter(trigger_name).get_wide());
				}
			}
		}

		if (scenario->bsp_switch_transition_volumes.count > 0)
		{
			qsort_elements(tag_block_get_address(&scenario->bsp_switch_transition_volumes), scenario->bsp_switch_transition_volumes.count, sizeof(s_scenario_bsp_switch_transition_volume), bsp_switch_transition_volume_compare, NULL);
		}
	}
}

static bool bsp_switch_transition_volume_compare(void const *a, void const *b, void const *compare_data)
{
	return ((s_scenario_bsp_switch_transition_volume const *)a)->bsp_index_key > ((s_scenario_bsp_switch_transition_volume const *)b)->bsp_index_key;
}

static bool scenario_block_postprocess(long tag_index, void *element, bool for_editing)
{
	if (!for_editing)
	{
		scenario_delete_data_in_resources((scenario *)element);
	}

	return true;
}

static bool scenario_postprocess(long tag_index, bool for_editing)
{
	scenario *scenario = (struct scenario *)tag_get(SCENARIO_GROUP_TAG, tag_index);

	tag_data_resize(&scenario->hs_syntax_data, 0);
	tag_block_resize(&scenario->old_structure_physics, 0);

	if (!game_in_editor() && !for_editing)
	{
		merge_scenario(tag_index, scenario);
		tag_block_delete_all_elements_and_adjust_indexes(tag_index, &scenario->editor_folders);
	}

	if (!for_editing)
	{
		merge_scenario_resources(tag_index);
		scenario_postprocess_object_identifiers(tag_index);
		scenario_convert_simulated_scenery_to_crates(tag_index);
	}

	{
		c_tag_group_dependencies_tracking_suspender scenario_dependency_suppressor;
		short structure_bsp_index;

		scenario_placement_postprocess_object_names(scenario, for_editing);
		scenario_build_bsp_switch_triggers(tag_index, for_editing);

		/* old scenarios have only one structure */
		if (scenario->structure_bsp_references.count == 0 && strlen_debug(scenario->old_structure_bsp_reference.name) > 0)
		{
			tag_block_resize(&scenario->structure_bsp_references, 1);
			tag_reference_set(&TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 4203, scenario)->structure_bsp_references, 0, scenario_structure_bsp_reference)->structure_bsp, scenario->old_structure_bsp_reference.group_tag, scenario->old_structure_bsp_reference.name);
		}

		for (structure_bsp_index = 0; structure_bsp_index < scenario->structure_bsp_references.count; structure_bsp_index++)
		{
			scenario_structure_bsp_reference *reference = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 4212, scenario)->structure_bsp_references, structure_bsp_index, scenario_structure_bsp_reference);
			short other_structure_bsp_index;

			for (other_structure_bsp_index = structure_bsp_index + 1; other_structure_bsp_index < scenario->structure_bsp_references.count; other_structure_bsp_index++)
			{
				scenario_structure_bsp_reference *other_reference = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 4217, scenario)->structure_bsp_references, other_structure_bsp_index, scenario_structure_bsp_reference);

				if (!csstricmp(reference->structure_bsp.name, other_reference->structure_bsp.name))
				{
					error(_error_silent, c_string_resource(2711).c_str(), c_string_converter(tag_get_name(tag_index)).get_wide(), c_string_converter(reference->structure_bsp.name).get_wide());
				}

				if (!csstricmp(reference->structure_lightmap.name, other_reference->structure_lightmap.name))
				{
					error(_error_silent, c_string_resource(2712).c_str(), c_string_converter(tag_get_name(tag_index)).get_wide(), c_string_converter(reference->structure_lightmap.name).get_wide());
					tag_reference_set(&other_reference->structure_lightmap, NONE, "");
				}
			}
		}

		if (scenario->decorators.count == 0)
		{
			tag_block_add_element(&scenario->decorators);
		}

		if (!for_editing)
		{
			c_decorator_placement_definition *decorator_placement;

			scenario_match_block_with_structure_bsps(tag_index, &scenario->cluster_data, scenario_cluster_data_get_bsp_reference, scenario_cluster_data_reset);
			scenario_match_block_with_structure_bsps(tag_index, &scenario->structure_bsp_lighting, scenario_structure_bsp_lighting_get_bsp_reference, scenario_structure_bsp_lighting_reset);

			decorator_placement = TAG_BLOCK_GET_ELEMENT(&scenario->decorators, 0, c_decorator_placement_definition);
			decorator_placement->build_buffers(tag_index);
			decorator_placement->prepare_for_cache(tag_index);
		}

		scenario_update_level_data(scenario);

		if (!for_editing)
		{
			for (long interpolator_index = 0; interpolator_index < scenario->interpolators.count; interpolator_index++)
			{
				s_scenario_interpolator *interpolator = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 4279, scenario)->interpolators, interpolator_index, s_scenario_interpolator);
				s_scenario_interpolator temp_interpolator_struct;

				if (interpolator->accelerator_interpolator_name != _string_id_empty_string)
				{
					interpolator->runtime_accelerator_interpolator_index = (short)tag_block_find_string_id(interpolator->accelerator_interpolator_name, &scenario->interpolators, (byte *)&temp_interpolator_struct.name - (byte *)&temp_interpolator_struct);

					if (interpolator->runtime_accelerator_interpolator_index == NONE)
					{
						error(_error_silent, c_string_resource(2713).c_str(), interpolator_index, c_string_converter(string_id_get_string_const(interpolator->name)).get_wide(), c_string_converter(string_id_get_string_const(interpolator->accelerator_interpolator_name)).get_wide());
					}
				}
				else
				{
					interpolator->runtime_accelerator_interpolator_index = NONE;
				}

				if (interpolator->multiplier_interpolator_name != _string_id_empty_string)
				{
					interpolator->runtime_multiplier_interpolator_index = (short)tag_block_find_string_id(interpolator->multiplier_interpolator_name, &scenario->interpolators, (byte *)&temp_interpolator_struct.name - (byte *)&temp_interpolator_struct);

					if (interpolator->runtime_multiplier_interpolator_index == NONE)
					{
						error(_error_silent, c_string_resource(2714).c_str(), interpolator_index, c_string_converter(string_id_get_string_const(interpolator->name)).get_wide(), c_string_converter(string_id_get_string_const(interpolator->multiplier_interpolator_name)).get_wide());
					}
				}
				else
				{
					interpolator->runtime_multiplier_interpolator_index = NONE;
				}
			}

			for (long fog_index = 0; fog_index < scenario->atmospheric_fog_palette.count; fog_index++)
			{
				s_scenario_atmospheric_fog_palette_entry *fog = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 4351, scenario)->atmospheric_fog_palette, fog_index, s_scenario_atmospheric_fog_palette_entry);
				unsigned long invalid_mixer_bit_vector[BIT_VECTOR_SIZE_IN_LONGS(k_maximum_mixers_per_scenario_atmospheric_fog_palette_entry)];
				long mixer_index;

				csmemset(invalid_mixer_bit_vector, 0, sizeof(invalid_mixer_bit_vector));

				for (mixer_index = 0; mixer_index < fog->mixers.count; mixer_index++)
				{
					s_scenario_atmospheric_fog_mixer *mixer = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 4359, fog)->mixers, mixer_index, s_scenario_atmospheric_fog_mixer);
					s_scenario_atmospheric_fog_palette_entry temp_palette_entry_struct;
					s_scenario_interpolator temp_interpolator_struct;

					mixer->runtime_atmospheric_fog_source_index = (short)tag_block_find_string_id(mixer->atmospheric_fog_source_name, &scenario->atmospheric_fog_palette, (byte *)&temp_palette_entry_struct.name - (byte *)&temp_palette_entry_struct);
					mixer->runtime_interpolator_index = (short)tag_block_find_string_id(mixer->interpolator_name, &scenario->interpolators, (byte *)&temp_interpolator_struct.name - (byte *)&temp_interpolator_struct);

					if (mixer->runtime_atmospheric_fog_source_index == NONE)
					{
						error(_error_silent, c_string_resource(2715).c_str(), fog_index, c_string_converter(string_id_get_string_const(fog->name)).get_wide(), mixer_index, c_string_converter(string_id_get_string_const(mixer->atmospheric_fog_source_name)).get_wide());
						BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 4389, invalid_mixer_bit_vector), mixer_index, true);
					}
					else if (mixer->runtime_atmospheric_fog_source_index == fog_index)
					{
						error(_error_silent, c_string_resource(2716).c_str(), fog_index, c_string_converter(string_id_get_string_const(fog->name)).get_wide(), mixer_index);
						BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 4403, invalid_mixer_bit_vector), mixer_index, true);
					}

					if (mixer->runtime_interpolator_index == NONE)
					{
						error(_error_silent, c_string_resource(2717).c_str(), fog_index, c_string_converter(string_id_get_string_const(fog->name)).get_wide(), mixer_index, c_string_converter(string_id_get_string_const(mixer->interpolator_name)).get_wide());
						BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 4421, invalid_mixer_bit_vector), mixer_index, true);
					}
				}

				for (mixer_index = fog->mixers.count - 1; mixer_index >= 0; mixer_index--)
				{
					if (BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 4428, invalid_mixer_bit_vector), mixer_index))
					{
						/* an original bug: this removes the last mixer, not the invalid one */
						tag_block_resize(&fog->mixers, fog->mixers.count - 1);
					}
				}
			}

			{
				c_tag_group_dependencies_tracking_suspender fog_suppressor;

				for (long fog_index = 0; fog_index < scenario->planar_fog_palette.count; fog_index++)
				{
					s_scenario_planar_fog_palette_entry *fog = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 4442, scenario)->planar_fog_palette, fog_index, s_scenario_planar_fog_palette_entry);

					if (fog->planar_fog.index != NONE)
					{
						s_planar_fog_definition *definition = (s_planar_fog_definition *)tag_get(PLANAR_FOG_DEFINITION_TAG, fog->planar_fog.index);

						fog->runtime_global_material_type = definition->runtime_global_material_type;
					}
					else
					{
						fog->runtime_global_material_type = k_global_material_type_invalid;
					}
				}
			}

			{
				unsigned long invalid_screen_effect_reference_bit_vector[BIT_VECTOR_SIZE_IN_LONGS(k_maximum_screen_effect_references_per_scenario)];
				long screen_effect_index;

				csmemset(invalid_screen_effect_reference_bit_vector, 0, sizeof(invalid_screen_effect_reference_bit_vector));

				for (screen_effect_index = 0; screen_effect_index < scenario->screen_effect_references.count; screen_effect_index++)
				{
					s_scenario_screen_effect_reference *reference = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 4466, scenario)->screen_effect_references, screen_effect_index, s_scenario_screen_effect_reference);
					s_scenario_interpolator temp_interpolator_struct;

					if (reference->primary_input_name != _string_id_empty_string)
					{
						reference->runtime_primary_input_interpolator_index = (short)tag_block_find_string_id(reference->primary_input_name, &scenario->interpolators, (byte *)&temp_interpolator_struct.name - (byte *)&temp_interpolator_struct);

						if (reference->runtime_primary_input_interpolator_index == NONE)
						{
							error(_error_silent, c_string_resource(2718).c_str(), screen_effect_index, c_string_converter(string_id_get_string_const(reference->primary_input_name)).get_wide());
							BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 4487, invalid_screen_effect_reference_bit_vector), screen_effect_index, true);
						}
					}
					else
					{
						reference->runtime_primary_input_interpolator_index = NONE;
					}

					if (reference->secondary_input_name != _string_id_empty_string)
					{
						reference->runtime_secondary_input_interpolator_index = (short)tag_block_find_string_id(reference->secondary_input_name, &scenario->interpolators, (byte *)&temp_interpolator_struct.name - (byte *)&temp_interpolator_struct);

						if (reference->runtime_secondary_input_interpolator_index == NONE)
						{
							error(_error_silent, c_string_resource(2719).c_str(), screen_effect_index, c_string_converter(string_id_get_string_const(reference->secondary_input_name)).get_wide());
							BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 4513, invalid_screen_effect_reference_bit_vector), screen_effect_index, true);
						}
					}
					else
					{
						reference->runtime_secondary_input_interpolator_index = NONE;
					}
				}

				for (screen_effect_index = scenario->screen_effect_references.count - 1; screen_effect_index >= 0; screen_effect_index--)
				{
					if (BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 4525, invalid_screen_effect_reference_bit_vector), screen_effect_index))
					{
						/* the same bug */
						tag_block_resize(&scenario->screen_effect_references, scenario->screen_effect_references.count - 1);
					}
				}

			}

			tag_block_delete_all_elements(&scenario->simulation_definition_table);
			tag_block_delete_all_elements(&scenario->shared_references);
		}
	}

	return true;
}

static long tag_block_find_string_id(string_id name, tag_block const *block, long name_offset)
{
	long result = NONE;

	match_assert(THIS_FILE, 4144, block);

	if (name != _string_id_empty_string)
	{
		for (long index = 0; index < block->count; index++)
		{
			void const *element = tag_block_get_element(block, index);
			string_id const *element_name = (string_id const *)((byte const *)element + name_offset);

			if (name == *element_name)
			{
				result = index;
				break;
			}
		}
	}

	return result;
}

static void merge_scenario(long tag_index, scenario *scenario)
{
	short reference_index;

	for (reference_index = 0; reference_index < scenario->scenario_references.count; reference_index++)
	{
		scenario_child_scenario_reference *reference = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 4575, scenario)->scenario_references, reference_index, scenario_child_scenario_reference);
		long child_index = tag_loaded(reference->scenario.group_tag, reference->scenario.name);

		if (child_index != NONE)
		{
			struct scenario *child_scenario = (struct scenario *)tag_get(SCENARIO_GROUP_TAG, child_index);
			tag_block *object_names = &scenario->object_names;
			tag_block *child_object_names = &child_scenario->object_names;
			short child_name_index;

			for (child_name_index = 0; child_name_index < child_object_names->count; child_name_index++)
			{
				scenario_object_name *child_name = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 4591, child_scenario)->object_names, child_name_index, scenario_object_name);
				short name_index;

				for (name_index = 0; name_index < object_names->count; name_index++)
				{
					scenario_object_name *name = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 4596, scenario)->object_names, name_index, scenario_object_name);

					if (!csstricmp(name->name, child_name->name))
					{
						error(_error_silent, c_string_resource(2720).c_str());
						error(_error_silent, c_string_resource(2721).c_str(), c_string_converter(name->name).get_wide(), c_string_converter(tag_name_strip_path(tag_get_name(tag_index))).get_wide(), c_string_converter(tag_name_strip_path(tag_get_name(child_index))).get_wide());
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

					match_assert(THIS_FILE, 4632, parent_scan_state.field==child_scan_state.field);
					match_assert(THIS_FILE, 4633, parent_scan_state.field->type==_field_block);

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

					match_assert(THIS_FILE, 4668, parent_scan_state.field==child_scan_state.field);
					match_assert(THIS_FILE, 4669, parent_scan_state.field->type==_field_block);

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
								match_vassert(THIS_FILE, 4688, false, csnzprintf(temporary, sizeof(temporary), sizeof(temporary), "can't add any more items to scenario block '%s'", child_block->definition->name));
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
			error(_error_silent, c_string_resource(2722).c_str(), c_string_converter(reference->scenario.name).get_wide());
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

static void merge_scenario_resources(long tag_index)
{
	scenario_merge_scenario_resources(tag_index);
	scenario_merge_hs_source(tag_index);
	scenario_merge_ai_resources(tag_index, game_in_editor());
}

/* moves the elements of a block to the places of the structure bsps they belong to */
static void scenario_match_block_with_structure_bsps(long tag_index, tag_block *slave_block, get_bsp_reference_proc get_bsp_reference, reset_slave_element_proc reset_slave_element)
{
	scenario *scenario;
	long new_structure_bsp_count;
	c_static_array<long, MAXIMUM_STRUCTURE_BSPS_PER_SCENARIO> old_to_new_slave_index_map;
	c_static_array<long, MAXIMUM_STRUCTURE_BSPS_PER_SCENARIO> old_slave_from_new_structure_bsp_map;

	match_assert(THIS_FILE, 4729, slave_block);
	match_assert(THIS_FILE, 4730, get_bsp_reference);

	scenario = (struct scenario *)tag_get(SCENARIO_GROUP_TAG, tag_index);

	match_assert(THIS_FILE, 4733, scenario);

	new_structure_bsp_count = scenario->structure_bsp_references.count;
	old_to_new_slave_index_map.set_all(NONE);
	old_slave_from_new_structure_bsp_map.set_all(NONE);

	for (long old_slave_index = 0; old_slave_index < slave_block->count; old_slave_index++)
	{
		void *slave_element = tag_block_get_element(slave_block, old_slave_index);
		tag_reference *original_bsp_reference = get_bsp_reference(slave_element);

		match_assert(THIS_FILE, 4747, original_bsp_reference);

		for (long new_structure_bsp_index = 0; new_structure_bsp_index < new_structure_bsp_count; new_structure_bsp_index++)
		{
			scenario_structure_bsp_reference *structure_bsp_reference = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 4751, scenario)->structure_bsp_references, new_structure_bsp_index, scenario_structure_bsp_reference);

			if (tag_references_match(original_bsp_reference, &structure_bsp_reference->structure_bsp) &&
				old_slave_from_new_structure_bsp_map[new_structure_bsp_index] == NONE &&
				old_to_new_slave_index_map[old_slave_index] == NONE)
			{
				old_slave_from_new_structure_bsp_map[new_structure_bsp_index] = old_slave_index;
				old_to_new_slave_index_map[old_slave_index] = new_structure_bsp_index;
			}
		}
	}

	if (slave_block->count < new_structure_bsp_count)
	{
		tag_block_resize(slave_block, new_structure_bsp_count);
	}

	for (long old_slave_index = 0; old_slave_index < new_structure_bsp_count; old_slave_index++)
	{
		long new_structure_bsp_index = old_to_new_slave_index_map[old_slave_index];

		if (new_structure_bsp_index == NONE)
		{
			new_structure_bsp_index = std::find(old_slave_from_new_structure_bsp_map.get_elements(), old_slave_from_new_structure_bsp_map.get_elements() + MAXIMUM_STRUCTURE_BSPS_PER_SCENARIO, NONE) - old_slave_from_new_structure_bsp_map.get_elements();

			match_assert(THIS_FILE, 4786, old_slave_from_new_structure_bsp_map.valid(new_structure_bsp_index));

			if (new_structure_bsp_index < scenario->structure_bsp_references.count)
			{
				void *slave_element;
				tag_reference *original_bsp_reference;
				scenario_structure_bsp_reference *structure_bsp_reference;

				old_to_new_slave_index_map[old_slave_index] = new_structure_bsp_index;
				old_slave_from_new_structure_bsp_map[new_structure_bsp_index] = old_slave_index;

				slave_element = tag_block_get_element(slave_block, old_slave_index);
				original_bsp_reference = get_bsp_reference(slave_element);
				structure_bsp_reference = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 4796, scenario)->structure_bsp_references, new_structure_bsp_index, scenario_structure_bsp_reference);

				match_assert(THIS_FILE, 4797, original_bsp_reference);

				tag_reference_set(original_bsp_reference, structure_bsp_reference->structure_bsp.group_tag, structure_bsp_reference->structure_bsp.name);

				if (reset_slave_element)
				{
					reset_slave_element(slave_element);
				}
			}
			else
			{
				match_assert(THIS_FILE, 4809, slave_block->count>new_structure_bsp_count);
			}
		}
	}

	for (long new_structure_bsp_index = 0; new_structure_bsp_index < new_structure_bsp_count; new_structure_bsp_index++)
	{
		long old_slave_index = old_slave_from_new_structure_bsp_map[new_structure_bsp_index];

		match_assert(THIS_FILE, 4818, old_slave_index!=NONE);

		if (old_slave_index != new_structure_bsp_index)
		{
			long displaced_structure_bsp_index = old_to_new_slave_index_map[new_structure_bsp_index];

			tag_block_swap_elements(slave_block, new_structure_bsp_index, old_slave_index);

			if (displaced_structure_bsp_index != NONE)
			{
				old_slave_from_new_structure_bsp_map[displaced_structure_bsp_index] = old_slave_index;
				old_to_new_slave_index_map[old_slave_index] = old_slave_from_new_structure_bsp_map[displaced_structure_bsp_index];
			}
		}
	}

	tag_block_resize(slave_block, new_structure_bsp_count);
}

static tag_reference *scenario_cluster_data_get_bsp_reference(void *element_address)
{
	match_assert(THIS_FILE, 4845, element_address);

	return &((s_scenario_cluster_data *)element_address)->structure_bsp;
}

static void scenario_cluster_data_reset(void *element_address)
{
	match_assert(THIS_FILE, 4852, element_address);

	s_scenario_cluster_data *cluster_data = (s_scenario_cluster_data *)element_address;

	tag_block_delete_all_elements(&cluster_data->background_sounds);
	tag_block_delete_all_elements(&cluster_data->sound_environments);
	tag_block_delete_all_elements(&cluster_data->weather_properties);
	tag_block_delete_all_elements(&cluster_data->atmospheric_fog_properties);
	tag_block_delete_all_elements(&cluster_data->cluster_centroids);
}

static tag_reference *scenario_structure_bsp_lighting_get_bsp_reference(void *element_address)
{
	match_assert(THIS_FILE, 4866, element_address);

	return &((s_scenario_structure_bsp_spherical_harmonic_lighting *)element_address)->structure_bsp;
}

static void scenario_structure_bsp_lighting_reset(void *element_address)
{
	match_assert(THIS_FILE, 4873, element_address);

	s_scenario_structure_bsp_spherical_harmonic_lighting *lighting = (s_scenario_structure_bsp_spherical_harmonic_lighting *)element_address;

	tag_block_delete_all_elements(&lighting->lighting_points);
}

void scenario_attach_structure_bsp(long scenario_index, long structure_bsp_index, short structure_bsp_reference_index)
{
	c_structure_object_updater _clint_was_here(scenario_index, structure_bsp_index, structure_bsp_reference_index);
}

c_structure_object_updater::c_structure_object_updater(long scenario_index, long structure_bsp_index, short structure_bsp_reference_index) :
	m_scenario_index(scenario_index),
	m_structure_bsp_index(structure_bsp_index),
	m_structure_bsp_reference_index(structure_bsp_reference_index)
{
	scenario *scenario = (struct scenario *)tag_get(SCENARIO_GROUP_TAG, scenario_index);

	csmemset(m_valid_structure_objects, 0, sizeof(m_valid_structure_objects));

	for (e_object_type object_type = (e_object_type)0; object_type < NUMBER_OF_OBJECT_TYPES; ++object_type)
	{
		array_template<long> palette_map;

		update_palette(object_type, &palette_map);
		update_objects(object_type, &palette_map);
		create_objects(object_type, &palette_map);
	}

	/* the same object can come from more than one structure bsp */
	for (e_object_type object_type = (e_object_type)0; object_type < NUMBER_OF_OBJECT_TYPES; ++object_type)
	{
		object_type_definition *definition = object_type_definition_get(object_type);

		if (definition->placement_tag_block_offset != NONE && definition->palette_tag_block_offset != NONE)
		{
			long scenario_datum_element_size;
			tag_block *datums = scenario_get_object_type_scenario_datums(scenario, object_type, &scenario_datum_element_size);
			array_template<unsigned long> duplicate_structure_objects;

			duplicate_structure_objects.resize(BIT_VECTOR_SIZE_IN_LONGS(datums->count));
			duplicate_structure_objects.bit_vector_clear();

			for (long datum_index = 0; datum_index < datums->count; datum_index++)
			{
				s_scenario_object *scenario_object = (s_scenario_object *)tag_block_get_element_with_size(datums, datum_index, scenario_datum_element_size);

				if (scenario_object->object.object_identifier.get_source() == _object_source_structure_object)
				{
					for (long other_datum_index = datum_index + 1; other_datum_index < datums->count; other_datum_index++)
					{
						s_scenario_object *other_scenario_object = (s_scenario_object *)tag_block_get_element_with_size(datums, other_datum_index, scenario_datum_element_size);

						if (other_scenario_object->object.object_identifier.get_source() == _object_source_structure_object &&
							scenario_object->object.object_identifier.get_structure_object_unique_id() == other_scenario_object->object.object_identifier.get_structure_object_unique_id() &&
							scenario_object->header.palette_entry_index == other_scenario_object->header.palette_entry_index &&
							fabs(scenario_object->object.position.x - other_scenario_object->object.position.x) < k_real_epsilon &&
							fabs(scenario_object->object.position.y - other_scenario_object->object.position.y) < k_real_epsilon &&
							fabs(scenario_object->object.position.z - other_scenario_object->object.position.z) < k_real_epsilon &&
							fabs(scenario_object->object.rotation.yaw - other_scenario_object->object.rotation.yaw) < k_real_epsilon &&
							fabs(scenario_object->object.rotation.pitch - other_scenario_object->object.rotation.pitch) < k_real_epsilon &&
							fabs(scenario_object->object.rotation.roll - other_scenario_object->object.rotation.roll) < k_real_epsilon &&
							(scenario_object->header.name_index == NONE || other_scenario_object->header.name_index == NONE))
						{
							long deleted_datum_index = NONE;
							e_scenario_object_bsp_placement_policy policy = _scenario_object_bsp_placement_manual_flags;
							word manual_bsp_flags = 0;

							/* the one with a name stays */
							if (scenario_object->header.name_index != NONE)
							{
								deleted_datum_index = other_datum_index;
							}
							else if (other_scenario_object->header.name_index != NONE)
							{
								deleted_datum_index = datum_index;
							}

							if (scenario_object->object.bsp_placement_policy == _scenario_object_bsp_placement_always)
							{
								policy = _scenario_object_bsp_placement_always;

								if (deleted_datum_index == NONE)
								{
									deleted_datum_index = other_datum_index;
								}
							}
							else if (other_scenario_object->object.bsp_placement_policy == _scenario_object_bsp_placement_always)
							{
								policy = _scenario_object_bsp_placement_always;

								if (deleted_datum_index == NONE)
								{
									deleted_datum_index = datum_index;
								}
							}
							else
							{
								if (scenario_object->object.bsp_placement_policy == _scenario_object_bsp_placement_manual_flags)
								{
									manual_bsp_flags |= scenario_object->object.manual_bsp_flags;
								}
								else
								{
									SET_FLAG(manual_bsp_flags, scenario_object->object.object_identifier.get_origin_bsp(), true);
								}

								if (other_scenario_object->object.bsp_placement_policy == _scenario_object_bsp_placement_manual_flags)
								{
									manual_bsp_flags |= other_scenario_object->object.manual_bsp_flags;
								}
								else
								{
									SET_FLAG(manual_bsp_flags, other_scenario_object->object.object_identifier.get_origin_bsp(), true);
								}

								if (deleted_datum_index == NONE)
								{
									deleted_datum_index = other_datum_index;
								}
							}

							if (deleted_datum_index == other_datum_index)
							{
								scenario_object->object.bsp_placement_policy = policy;
								scenario_object->object.manual_bsp_flags = manual_bsp_flags;
							}
							else if (deleted_datum_index == datum_index)
							{
								other_scenario_object->object.bsp_placement_policy = policy;
								other_scenario_object->object.manual_bsp_flags = manual_bsp_flags;
							}

							if (deleted_datum_index != NONE)
							{
								duplicate_structure_objects.bit_vector_set_flag(deleted_datum_index, true);
							}
						}
					}
				}
			}

			tag_block_delete_elements_and_adjust_indexes(scenario_index, datums, duplicate_structure_objects.get_elements());
		}
	}

	for (long object_name_index = 0; object_name_index < scenario->object_names.count; object_name_index++)
	{
		scenario_object_name *object_name = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 5023, scenario)->object_names, object_name_index, scenario_object_name);

		if (object_name->runtime_object_type != NONE && object_name->runtime_scenario_datum_index != NONE)
		{
			tag_block *datums = scenario_get_object_type_scenario_datums(scenario, (e_object_type)object_name->runtime_object_type, NULL);
			s_scenario_object *scenario_object = (s_scenario_object *)tag_block_get_element(datums, object_name->runtime_scenario_datum_index);

			match_assert(THIS_FILE, 5030, scenario_object->header.name_index==object_name_index);
		}
	}
}

/* which entry of the scenario's palette every entry of the structure bsp's palette is */
void c_structure_object_updater::update_palette(e_object_type object_type, array_template<long> *structure_to_scenario_palette_map)
{
	object_type_definition *definition = object_type_definition_get(object_type);

	if (definition->placement_tag_block_offset != NONE && definition->palette_tag_block_offset != NONE)
	{
		scenario *scenario = (struct scenario *)tag_get(SCENARIO_GROUP_TAG, m_scenario_index);
		structure_bsp *structure = (struct structure_bsp *)tag_get(STRUCTURE_BSP_TAG, m_structure_bsp_index);
		tag_block *palette;

		match_assert(THIS_FILE, 5245, structure);

		palette = scenario_get_object_type_scenario_palette(scenario, object_type);
		structure_to_scenario_palette_map->resize(structure->environment_object_palette.count);

		for (long palette_entry_index = 0; palette_entry_index < structure->environment_object_palette.count; palette_entry_index++)
		{
			structure_environment_object_palette_entry *structure_palette_entry = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 5252, structure)->environment_object_palette, palette_entry_index, structure_environment_object_palette_entry);
			long scenario_palette_entry_index = NONE;

			if (TEST_FLAG(structure_palette_entry->runtime_object_type_flags, object_type))
			{
				scenario_palette_entry_index = get_palette_entry_index(object_type, palette, structure_palette_entry);
			}

			structure_to_scenario_palette_map->element(palette_entry_index) = scenario_palette_entry_index;
		}
	}
}

long c_structure_object_updater::get_palette_entry_index(e_object_type object_type, tag_block *palette, structure_environment_object_palette_entry const *structure_palette_entry)
{
	long result = NONE;

	for (long palette_entry_index = 0; palette_entry_index < palette->count; palette_entry_index++)
	{
		scenario_object_palette_entry *palette_entry = TAG_BLOCK_GET_ELEMENT(palette, palette_entry_index, scenario_object_palette_entry);

		if (csstricmp(structure_palette_entry->definition.name, palette_entry->reference.name) == 0)
		{
			result = palette_entry_index;
			break;
		}
	}

	if (result == NONE)
	{
		result = tag_block_add_element(palette);

		if (result != NONE)
		{
			scenario_object_palette_entry *palette_entry = TAG_BLOCK_GET_ELEMENT(palette, result, scenario_object_palette_entry);

			tag_reference_set(&palette_entry->reference, object_type_definition_get(object_type)->group_tag, structure_palette_entry->definition.name);

			bool resolved = resolve_tag_reference(&palette_entry->reference);

			if (!resolved)
			{
				error(_error_category_environment, _error_silent, c_string_resource(2724).c_str(), c_string_converter(palette_entry->reference.name).get_wide(), c_string_converter(tag_group_get(palette_entry->reference.group_tag)->name).get_wide());
			}
		}
	}

	return result;
}

/* the objects the scenario has already */
void c_structure_object_updater::update_objects(e_object_type object_type, array_template<long> const *structure_to_scenario_palette_map)
{
	object_type_definition *definition = object_type_definition_get(object_type);

	match_assert(THIS_FILE, 5272, structure_to_scenario_palette_map);

	if (definition->placement_tag_block_offset != NONE && definition->palette_tag_block_offset != NONE)
	{
		scenario *scenario = (struct scenario *)tag_get(SCENARIO_GROUP_TAG, m_scenario_index);
		structure_bsp *structure = (struct structure_bsp *)tag_get(STRUCTURE_BSP_TAG, m_structure_bsp_index);
		long scenario_datum_element_size;
		tag_block *datums = scenario_get_object_type_scenario_datums(scenario, object_type, &scenario_datum_element_size);
		bool has_permutation = TEST_FLAG(k_object_types_with_permutation, object_type) && definition->placement_tag_block_element_size >= sizeof(s_scenario_object_with_permutation);
		array_template<unsigned long> deleted_items;

		deleted_items.resize(datums->count);
		deleted_items.bit_vector_clear();

		for (long datum_index = 0; datum_index < datums->count; datum_index++)
		{
			s_scenario_object *scenario_object = (s_scenario_object *)tag_block_get_element_with_size(datums, datum_index, scenario_datum_element_size);

			if (scenario_object->object.object_identifier.get_source() == _object_source_structure_object)
			{
				if (scenario_object->object.object_identifier.get_origin_bsp() == NONE)
				{
					deleted_items.bit_vector_set_flag(datum_index, true);
				}
				else if (scenario_object->object.object_identifier.get_origin_bsp() == m_structure_bsp_reference_index)
				{
					long unique_id = scenario_object->object.object_identifier.get_structure_object_unique_id();
					long structure_object_index = find_structure_object(unique_id);

					if (structure_object_index == NONE || BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 5308, m_valid_structure_objects), structure_object_index))
					{
						if (scenario_object->object.placement_flags.test(_scenario_object_placement_editor_lock_type_bit) ||
							scenario_object->object.placement_flags.test(_scenario_object_placement_editor_lock_position_and_rotation_bit))
						{
							/* its marker is gone */
							deleted_items.bit_vector_set_flag(datum_index, true);
						}
					}
					else
					{
						structure_environment_object *structure_object = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 5319, structure)->environment_objects, structure_object_index, structure_environment_object);
						e_object_type structure_object_type = object_type_from_group_tag(structure_object->exported_object_type);

						if (!scenario_object->object.placement_flags.test(_scenario_object_placement_editor_lock_type_bit) || structure_object_type == NONE || structure_object_type == object_type)
						{
							update_object(scenario_object, structure_object, structure_to_scenario_palette_map);
							BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 5327, m_valid_structure_objects), structure_object_index, true);
						}
						else
						{
							s_moved_object &moved_object = m_moved_objects.new_element();

							moved_object.index = structure_object_index;
							moved_object.has_permutation = has_permutation;

							if (has_permutation)
							{
								moved_object.scenario_object = *(s_scenario_object_with_permutation *)scenario_object;
							}
							else
							{
								*(s_scenario_object *)&moved_object.scenario_object = *scenario_object;
							}

							deleted_items.bit_vector_set_flag(datum_index, true);
						}
					}
				}
			}
		}

		tag_block_delete_elements_and_adjust_indexes(m_scenario_index, datums, deleted_items.get_elements());
	}
}

long c_structure_object_updater::find_structure_object(long unique_id)
{
	long result = NONE;
	structure_bsp *structure = (struct structure_bsp *)tag_get(STRUCTURE_BSP_TAG, m_structure_bsp_index);

	match_assert(THIS_FILE, 5110, structure);

	for (long structure_object_index = 0; structure_object_index < structure->environment_objects.count; structure_object_index++)
	{
		structure_environment_object *structure_object = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 5114, structure)->environment_objects, structure_object_index, structure_environment_object);

		if (structure_object->unique_id == unique_id)
		{
			result = structure_object_index;
			break;
		}
	}

	return result;
}

/* the objects that are new in the structure bsp or changed their type */
void c_structure_object_updater::update_object(s_scenario_object *scenario_object, structure_environment_object const *structure_object, array_template<long> const *structure_to_scenario_palette_map)
{
	if (scenario_object->object.placement_flags.test(_scenario_object_placement_editor_lock_position_and_rotation_bit))
	{
		real_matrix4x3 rotation_matrix;

		scenario_object->object.position = structure_object->position;
		matrix4x3_rotation_from_quaternion(&rotation_matrix, &structure_object->rotation);
		matrix4x3_rotation_to_angles(&rotation_matrix, &scenario_object->object.rotation);
	}

	if (scenario_object->object.placement_flags.test(_scenario_object_placement_editor_lock_type_bit) && structure_object->palette_index != NONE)
	{
		scenario_object->header.palette_entry_index = (short)structure_to_scenario_palette_map->element(structure_object->palette_index);
	}

	bool structure_object_has_name = strlen_debug(structure_object->scenario_object_name) > 0;
	scenario *scenario = (struct scenario *)tag_get(SCENARIO_GROUP_TAG, m_scenario_index);

	if (scenario_object->object.placement_flags.test(_scenario_object_placement_editor_lock_name_bit))
	{
		if (structure_object_has_name)
		{
			short existing_name_index = scenario_object_name_index_from_string(scenario, structure_object->scenario_object_name);

			if (existing_name_index == NONE)
			{
				short name_index = (short)(scenario_object->header.name_index == NONE ? tag_block_add_element(&scenario->object_names) : scenario_object->header.name_index);

				if (name_index != NONE)
				{
					scenario_object_name *object_name = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 5183, scenario)->object_names, name_index, scenario_object_name);

					csstrnzcpy(object_name->name, structure_object->scenario_object_name, sizeof(object_name->name));
					scenario_object->header.name_index = name_index;
				}
				else
				{
					error(_error_silent, c_string_resource(2725).c_str(), c_string_converter(structure_object->scenario_object_name).get_wide());
				}
			}
			else if (existing_name_index != scenario_object->header.name_index)
			{
				error(_error_silent, c_string_resource(2726).c_str(), c_string_converter(structure_object->scenario_object_name).get_wide());
				scenario_object->header.name_index = NONE;
			}
		}
		else if (scenario_object->header.name_index != NONE)
		{
			tag_block_delete_element_and_adjust_indexes(m_scenario_index, &scenario->object_names, scenario_object->header.name_index);
		}
	}
	else if (structure_object_has_name && scenario_object->header.name_index != NONE)
	{
		scenario_object_name *object_name = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 5221, scenario)->object_names, scenario_object->header.name_index, scenario_object_name);

		error(_error_silent, c_string_resource(2727).c_str(), c_string_converter(structure_object->name).get_wide(), c_string_converter(object_name->name).get_wide());
	}
}

void c_structure_object_updater::create_objects(e_object_type object_type, array_template<long> const *structure_to_scenario_palette_map)
{
	object_type_definition *definition = object_type_definition_get(object_type);

	match_assert(THIS_FILE, 5364, structure_to_scenario_palette_map);

	if (definition->placement_tag_block_offset != NONE && definition->palette_tag_block_offset != NONE)
	{
		scenario *scenario = (struct scenario *)tag_get(SCENARIO_GROUP_TAG, m_scenario_index);
		structure_bsp *structure = (struct structure_bsp *)tag_get(STRUCTURE_BSP_TAG, m_structure_bsp_index);
		long scenario_datum_element_size;
		tag_block *datums;
		bool has_permutation;

		match_assert(THIS_FILE, 5371, structure);

		datums = scenario_get_object_type_scenario_datums(scenario, object_type, &scenario_datum_element_size);
		has_permutation = TEST_FLAG(k_object_types_with_permutation, object_type) && definition->placement_tag_block_element_size >= sizeof(s_scenario_object_with_permutation);

		for (long structure_object_index = 0; structure_object_index < structure->environment_objects.count; structure_object_index++)
		{
			if (!BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 5381, m_valid_structure_objects), structure_object_index))
			{
				structure_environment_object *structure_object = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 5383, structure)->environment_objects, structure_object_index, structure_environment_object);
				e_object_type structure_object_type = object_type_from_group_tag(structure_object->exported_object_type);

				if (object_type == structure_object_type)
				{
					long datum_index = tag_block_add_element(datums);

					if (datum_index != NONE)
					{
						s_scenario_object *scenario_object = (s_scenario_object *)tag_block_get_element_with_size(datums, datum_index, scenario_datum_element_size);
						long moved_object_index;

						scenario_object->object.placement_flags.set(_scenario_object_placement_editor_lock_position_and_rotation_bit, true);
						scenario_object->object.placement_flags.set(_scenario_object_placement_editor_lock_type_bit, true);
						scenario_object->object.placement_flags.set(_scenario_object_placement_editor_lock_name_bit, true);

						moved_object_index = find_moved_object(structure_object_index);

						if (moved_object_index != NONE)
						{
							s_moved_object *fixup = &m_moved_objects.element(moved_object_index);

							match_assert(THIS_FILE, 5404, fixup->index==structure_object_index);

							if (fixup->has_permutation && has_permutation)
							{
								*(s_scenario_object_with_permutation *)scenario_object = fixup->scenario_object;
							}
							else
							{
								*scenario_object = *(s_scenario_object *)&fixup->scenario_object;
							}

							fixup->index = NONE;
						}

						scenario_object->object.object_identifier.create_from_structure(structure_object_type, m_structure_bsp_reference_index, structure_object->unique_id);
						update_object(scenario_object, structure_object, structure_to_scenario_palette_map);
						BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 5425, m_valid_structure_objects), structure_object_index, true);
					}
					else
					{
						report_error(object_type, "ran out of placement objects");
						return;
					}
				}
			}
		}
	}
}

void c_structure_object_updater::report_error(e_object_type object_type, char const *message)
{
	error(_error_silent, c_string_resource(2723).c_str(), c_string_converter(object_type_get_name(object_type)).get_wide(), c_string_converter(message).get_wide());
}

long c_structure_object_updater::find_moved_object(long structure_object_index)
{
	long result = NONE;

	for (long moved_object_index = 0, moved_object_count = m_moved_objects.size(); moved_object_index < moved_object_count; moved_object_index++)
	{
		if (m_moved_objects.get_element(moved_object_index)->index == structure_object_index)
		{
			result = moved_object_index;
			break;
		}
	}

	return result;
}

static wchar_t *format_netpoint(long tag_index, tag_block *block, long element_index, wchar_t *string, long string_size)
{
	scenario_netpoint *netpoint = TAG_BLOCK_GET_ELEMENT(block, element_index, scenario_netpoint);
	long type_string_id = 538;

	switch (netpoint->type)
	{
	case _netpoint_type_ctf_flag_spawn:
		type_string_id = 142;
		break;
	case _netpoint_type_ctf_flag_return:
		type_string_id = 143;
		break;
	case _netpoint_type_assault_bomb_spawn:
		type_string_id = 144;
		break;
	case _netpoint_type_assault_bomb_return:
		type_string_id = 145;
		break;
	case _netpoint_type_oddball_spawn:
		type_string_id = 146;
		break;
	case _netpoint_type_unused:
		type_string_id = 147;
		break;
	case _netpoint_type_race_checkpoint:
		type_string_id = 148;
		break;
	case _netpoint_type_teleporter_source:
		type_string_id = 149;
		break;
	case _netpoint_type_teleporter_destination:
		type_string_id = 150;
		break;
	case _netpoint_type_headhunter_bin:
		type_string_id = 151;
		break;
	case _netpoint_type_territories:
		type_string_id = 152;
		break;
	case _netpoint_type_hill_first:
		type_string_id = 153;
		break;
	case _netpoint_type_hill_first + 1:
		type_string_id = 154;
		break;
	case _netpoint_type_hill_first + 2:
		type_string_id = 155;
		break;
	case _netpoint_type_hill_first + 3:
		type_string_id = 156;
		break;
	case _netpoint_type_hill_first + 4:
		type_string_id = 157;
		break;
	case _netpoint_type_hill_first + 5:
		type_string_id = 158;
		break;
	case _netpoint_type_hill_first + 6:
		type_string_id = 159;
		break;
	case _netpoint_type_hill_last:
		type_string_id = 160;
		break;
	}

	char const *team_string_id = (char const *)537;

	if (netpoint->team_index >= 0 && netpoint->team_index < _netpoint_team_neutral + 1)
	{
		team_string_id = scenario_team_designator_enum_strings[netpoint->team_index];
	}

	csnzprintf(string, string_size, L"%s [%s]", c_string_resource(type_string_id), c_string_resource(team_string_id));

	return string;
}

static wchar_t *format_netgame_equipment(long tag_index, tag_block *block, long element_index, wchar_t *string, long string_size)
{
	scenario_netgame_equipment *equipment = TAG_BLOCK_GET_ELEMENT(block, element_index, scenario_netgame_equipment);
	long game_type_string_id = 557;
	wchar_t const *more_game_types = L"";
	char const *item_collection_name = "";

	switch (equipment->game_types[0])
	{
	case 0:
		game_type_string_id = 113;
		break;
	case 1:
		game_type_string_id = 115;
		break;
	case 9:
		game_type_string_id = 557;
		break;
	case 2:
		game_type_string_id = 117;
		break;
	case 3:
		game_type_string_id = 119;
		break;
	case 4:
		game_type_string_id = 121;
		break;
	case 7:
		game_type_string_id = 127;
		break;
	case 8:
		game_type_string_id = 129;
		break;
	case 10:
		game_type_string_id = 131;
		break;
	case 11:
		game_type_string_id = 557;
		break;
	case 12:
		game_type_string_id = 137;
		break;
	case 13:
		game_type_string_id = 139;
		break;
	case 14:
		game_type_string_id = 557;
		break;
	}

	for (long game_type_index = 1; game_type_index < (long)NUMBEROF(equipment->game_types); game_type_index++)
	{
		if (equipment->game_types[game_type_index])
		{
			more_game_types = L"*";
		}
	}

	for (char const *character = equipment->item_vehicle_collection.name; *character; character++)
	{
		if (*character == '\\' || *character == '/')
		{
			item_collection_name = character + 1;
		}
	}

	csnzprintf(string, string_size, L"%s %s %s", c_string_resource(game_type_string_id), more_game_types, c_string_converter(item_collection_name).get_wide());

	return string;
}

static void scenario_postprocess_object_identifiers(long tag_index)
{
	long duplicate_count = 0;
	scenario *scenario = (struct scenario *)tag_get(SCENARIO_GROUP_TAG, tag_index);

	match_assert(THIS_FILE, 5714, scenario);

	/* scenarios from before the objects had identifiers */
	if (scenario->environment_objects.count)
	{
		for (e_object_type object_type = (e_object_type)0; object_type < NUMBER_OF_OBJECT_TYPES; ++object_type)
		{
			object_type_definition *definition = object_type_definition_get(object_type);

			if (definition->placement_tag_block_offset != NONE && definition->palette_tag_block_offset != NONE)
			{
				long scenario_datum_element_size;
				tag_block *datums = scenario_get_object_type_scenario_datums(scenario, object_type, &scenario_datum_element_size);
				array_template<unsigned long> deleted_items;

				deleted_items.resize(datums->count);
				deleted_items.bit_vector_clear();

				for (long datum_index = 0; datum_index < datums->count; datum_index++)
				{
					s_scenario_object *scenario_object = (s_scenario_object *)tag_block_get_element_with_size(datums, datum_index, scenario_datum_element_size);
					bool keep_datum = false;

					if (scenario_object->object.object_identifier.get_source() == _object_source_legacy)
					{
						long environment_object_index = scenario_object->object.object_identifier.get_legacy_unique_id();

						if (IN_RANGE(environment_object_index, 0, scenario->environment_objects.count - 1))
						{
							scenario_environment_object *environment_object = TAG_BLOCK_GET_ELEMENT(&scenario->environment_objects, environment_object_index, scenario_environment_object);

							e_object_type environment_object_type = object_type_from_group_tag(environment_object->object_definition_tag);

							if (environment_object_type == object_type && environment_object->object_index == datum_index)
							{
								scenario_object->object.object_identifier.create_from_structure(object_type, environment_object->structure_bsp_index, environment_object->unique_id);
								keep_datum = true;
							}
						}
						else
						{
							keep_datum = environment_object_index == NONE;
						}
					}

					if (!keep_datum)
					{
						deleted_items.bit_vector_set_flag(datum_index, true);
					}
				}

				tag_block_delete_elements_and_adjust_indexes(tag_index, datums, deleted_items.get_elements());
			}
		}

		for (long environment_object_index = 0; environment_object_index < scenario->environment_objects.count; environment_object_index++)
		{
			scenario_environment_object *environment_object = TAG_BLOCK_GET_ELEMENT(&scenario->environment_objects, environment_object_index, scenario_environment_object);

			if (environment_object->object_index == NONE)
			{
				e_object_type environment_object_type = object_type_from_group_tag(environment_object->object_definition_tag);
				object_type_definition *definition;

				if (environment_object_type == NONE)
				{
					environment_object_type = _object_type_scenery;
				}

				definition = object_type_definition_get(environment_object_type);

				if (definition->placement_tag_block_offset != NONE && definition->palette_tag_block_offset != NONE)
				{
					long scenario_datum_element_size;
					tag_block *datums = scenario_get_object_type_scenario_datums(scenario, environment_object_type, &scenario_datum_element_size);
					long datum_index = tag_block_add_element(datums);

					if (datum_index != NONE)
					{
						s_scenario_object *scenario_object = (s_scenario_object *)tag_block_get_element_with_size(datums, datum_index, scenario_datum_element_size);

						scenario_object->object.placement_flags.set(_scenario_object_placement_editor_lock_position_and_rotation_bit, true);
						scenario_object->object.placement_flags.set(_scenario_object_placement_editor_lock_type_bit, true);
						scenario_object->object.placement_flags.set(_scenario_object_placement_never_bit, true);
						scenario_object->object.object_identifier.create_from_structure(environment_object_type, environment_object->structure_bsp_index, environment_object->unique_id);
					}
				}
			}
		}

		tag_block_delete_all_elements(&scenario->environment_objects);
	}

	for (e_object_type object_type = (e_object_type)0; object_type < NUMBER_OF_OBJECT_TYPES; ++object_type)
	{
		object_type_definition *definition = object_type_definition_get(object_type);

		if (definition->placement_tag_block_offset != NONE && definition->palette_tag_block_offset != NONE)
		{
			long scenario_datum_element_size;
			tag_block *datums = scenario_get_object_type_scenario_datums(scenario, object_type, &scenario_datum_element_size);

			for (long datum_index = 0; datum_index < datums->count; datum_index++)
			{
				s_scenario_object *scenario_object = (s_scenario_object *)tag_block_get_element_with_size(datums, datum_index, scenario_datum_element_size);

				if (scenario_object->object.object_identifier.get_source() == _object_source_legacy)
				{
					scenario_object->object.object_identifier.create_from_scenario(object_type, scenario_new_object_identifier(tag_index, object_type));
				}
			}
		}
	}

	for (e_object_type object_type = (e_object_type)0; object_type < NUMBER_OF_OBJECT_TYPES; ++object_type)
	{
		object_type_definition *definition = object_type_definition_get(object_type);

		if (definition->placement_tag_block_offset != NONE && definition->palette_tag_block_offset != NONE)
		{
			long scenario_datum_element_size;
			tag_block *datums = scenario_get_object_type_scenario_datums(scenario, object_type, &scenario_datum_element_size);
			array_template<unsigned long> duplicate_structure_objects;

			duplicate_structure_objects.resize(BIT_VECTOR_SIZE_IN_LONGS(datums->count));
			duplicate_structure_objects.bit_vector_clear();

			for (long datum_index = 0; datum_index < datums->count; datum_index++)
			{
				s_scenario_object *scenario_object = (s_scenario_object *)tag_block_get_element_with_size(datums, datum_index, scenario_datum_element_size);

				for (long other_datum_index = datum_index + 1; other_datum_index < datums->count; other_datum_index++)
				{
					s_scenario_object *other_scenario_object = (s_scenario_object *)tag_block_get_element_with_size(datums, other_datum_index, scenario_datum_element_size);

					if (scenario_object->object.object_identifier.is_equal(&other_scenario_object->object.object_identifier))
					{
						if (scenario_object->object.object_identifier.get_source() == _object_source_structure_object)
						{
							if (!duplicate_structure_objects.bit_vector_test_flag(other_datum_index))
							{
								duplicate_structure_objects.bit_vector_set_flag(other_datum_index, true);
								duplicate_count++;
							}
						}
						else
						{
							c_static_string<512> error_string;

							match_vassert(THIS_FILE, 5887, false, error_string.print(
								"scenario objects %s %d and %d have the same editor object id.\n"
								"This is most likely due to someone duplicating an object\n"
								"in guerilla rather than in sapien. This is user error, not\n"
								"a code error. However, if we go with my (MSN's) suggestion\n"
								"to have a copy_element_proc along side the new_element_proc,\n"
								"we can eliminate this error.\n"
								"This would require changes to the tag system.",
								definition->name, datum_index, other_datum_index));
						}
					}
				}
			}

			tag_block_delete_elements_and_adjust_indexes(tag_index, datums, duplicate_structure_objects.get_elements());
		}
	}

	if (duplicate_count > 0)
	{
		error(_error_delayed, c_string_resource(2728).c_str(), c_string_converter(tag_get_name(tag_index)).get_wide(), duplicate_count);
	}
}

/* scenery that is simulated by Havok has to be a crate */
static void scenario_convert_simulated_scenery_to_crates(long tag_index)
{
	c_tag_group_dependencies_tracking_suspender scenery_suppressor;
	c_static_flags<k_maximum_scenery_per_scenario> updated_scenery(k_maximum_scenery_per_scenario, 0);
	c_static_array<long, k_maximum_scenery_palette_entries> scenery_to_crate_palette_index_map;
	scenario *scenario;

	csmemset(scenery_to_crate_palette_index_map.get_elements(), NONE, scenery_to_crate_palette_index_map.get_total_element_size());
	scenario = (struct scenario *)tag_get(SCENARIO_GROUP_TAG, tag_index);

	for (long palette_entry_index = 0; palette_entry_index < scenario->scenery_palette.count; palette_entry_index++)
	{
		scenario_object_palette_entry *scenery_palette_entry = TAG_BLOCK_GET_ELEMENT(&scenario->scenery_palette, palette_entry_index, scenario_object_palette_entry);

		if (scenery_palette_entry->reference.index != NONE)
		{
			scenery_definition *definition = (scenery_definition *)tag_get(SCENERY_DEFINITION_TAG, scenery_palette_entry->reference.index);

			if (TEST_FLAG(definition->scenery.flags, _scenery_physically_simulates_bit))
			{
				for (long crate_palette_entry_index = 0; crate_palette_entry_index < scenario->crate_palette.count; crate_palette_entry_index++)
				{
					scenario_object_palette_entry *crate_palette_entry = TAG_BLOCK_GET_ELEMENT(&scenario->crate_palette, crate_palette_entry_index, scenario_object_palette_entry);

					if (scenery_palette_entry->reference.name_length == crate_palette_entry->reference.name_length &&
						strcmp_debug(scenery_palette_entry->reference.name, crate_palette_entry->reference.name) == 0)
					{
						scenery_to_crate_palette_index_map[palette_entry_index] = crate_palette_entry_index;
						break;
					}
				}

				if (scenery_to_crate_palette_index_map[palette_entry_index] == NONE)
				{
					long crate_palette_entry_index = tag_block_add_element(&scenario->crate_palette);

					if (crate_palette_entry_index != NONE)
					{
						scenario_object_palette_entry *crate_palette_entry = TAG_BLOCK_GET_ELEMENT(&scenario->crate_palette, crate_palette_entry_index, scenario_object_palette_entry);

						tag_reference_set(&crate_palette_entry->reference, CRATE_DEFINITION_TAG, scenery_palette_entry->reference.name);

						if (!resolve_tag_reference(&crate_palette_entry->reference))
						{
							error(_error_category_tags, _error_silent, c_string_resource(2729).c_str(), c_string_converter(scenery_palette_entry->reference.name).get_wide());
						}

						scenery_to_crate_palette_index_map[palette_entry_index] = crate_palette_entry_index;
					}
				}
			}
		}
	}

	for (long scenery_index = 0; scenery_index < scenario->scenery.count; scenery_index++)
	{
		s_scenario_scenery *scenery = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 5976, scenario)->scenery, scenery_index, s_scenario_scenery);

		if (IN_RANGE(scenery->header.palette_entry_index, 0, scenario->scenery_palette.count - 1) &&
			scenery_to_crate_palette_index_map[scenery->header.palette_entry_index] != NONE &&
			scenery->object.object_identifier.get_source() == _object_source_editor)
		{
			long crate_index = tag_block_add_element(&scenario->crates);

			if (crate_index != NONE)
			{
				s_scenario_crate *crate = TAG_BLOCK_GET_ELEMENT(&scenario->crates, crate_index, s_scenario_crate);

				*(s_scenario_object *)crate = *(s_scenario_object *)scenery;
				crate->header.palette_entry_index = (short)scenery_to_crate_palette_index_map[scenery->header.palette_entry_index];
				crate->object.object_identifier.create_from_scenario(_object_type_crate, scenario_new_object_identifier(tag_index, _object_type_crate));
				updated_scenery.set(scenery_index, true);
			}
			else
			{
				error(_error_category_tags, _error_silent, c_string_resource(2730).c_str(), scenery_index);
			}
		}
	}

	tag_block_delete_elements_and_adjust_indexes(tag_index, &scenario->scenery, updated_scenery.get_bits_direct());
}

long scenario_new_object_identifier(long tag_index, e_object_type object_type)
{
	scenario *scenario = (struct scenario *)tag_get(SCENARIO_GROUP_TAG, tag_index);
	long result = NONE;

	if (IN_RANGE(object_type, 0, NUMBER_OF_OBJECT_TYPES - 1))
	{
		long new_identifier_salt;

		match_assert(THIS_FILE, 6031, scenario);

		new_identifier_salt = scenario->next_object_identifier_salts[object_type];

		match_assert(THIS_FILE, 6034, IN_RANGE(new_identifier_salt, 0, k_maximum_identifier_salt));

		scenario->next_object_identifier_salts[object_type]++;
		result = scenario_object_identifier_build(time(NULL), new_identifier_salt);
	}

	return result;
}

static bool scenario_object_name_postprocess(long tag_index, void *element, bool for_editing)
{
	scenario_object_name *object_name = (scenario_object_name *)element;

	object_name->runtime_object_type = NONE;
	object_name->runtime_scenario_datum_index = NONE;

	return true;
}

static tag_block *scenario_object_name_search_object_block(long tag_index, tag_field const *field, void const *block_index_reference, void const *element_address)
{
	match_assert(THIS_FILE, 6064, element_address);
	match_assert(THIS_FILE, 6065, pointer_difference(element_address, block_index_reference)==offsetof(scenario_object_name, runtime_scenario_datum_index));

	tag_block *result = NULL;
	scenario_object_name const *object_name = (scenario_object_name const *)element_address;

	if (tag_get_group_tag(tag_index) == SCENARIO_GROUP_TAG)
	{
		if (IN_RANGE(object_name->runtime_object_type, 0, NUMBER_OF_OBJECT_TYPES - 1))
		{
			object_type_definition *definition = object_type_definition_get((e_object_type)object_name->runtime_object_type);

			if (definition->placement_tag_block_offset != NONE)
			{
				result = scenario_get_object_type_scenario_datums((scenario *)tag_get(SCENARIO_GROUP_TAG, tag_index), (e_object_type)object_name->runtime_object_type, NULL);
			}
		}
	}

	return result;
}

static bool scenario_object_name_search_matches_definition(tag_field const *field, tag_block_definition const *block_definition)
{
	bool matches = false;

	for (e_object_type object_type = (e_object_type)0; object_type < NUMBER_OF_OBJECT_TYPES; ++object_type)
	{
		object_type_definition *definition = object_type_definition_get(object_type);

		if (definition->placement_tag_block_definition == block_definition)
		{
			matches = true;
			break;
		}
	}

	return matches;
}

/* copies the name and description of the level from the list of its strings */
static void scenario_update_level_data(scenario *scenario)
{
	if (scenario->level_data.count == 0)
	{
		tag_block_resize(&scenario->level_data, 1);
	}

	if (scenario->level_data.count > 0)
	{
		s_scenario_level_data *level_data = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 6115, scenario)->level_data, 0, s_scenario_level_data);
		s_campaign_ui_level_definition *campaign_level = NULL;
		s_multiplayer_ui_level_definition *multiplayer_level = NULL;

		if (resolve_tag_reference(&level_data->level_strings))
		{
			long string_list_index = level_data->level_strings.index;

			if (level_data->campaign_levels.count > 0)
			{
				campaign_level = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 6125, level_data)->campaign_levels, 0, s_campaign_ui_level_definition);
			}

			if (level_data->multiplayer_levels.count > 0)
			{
				multiplayer_level = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 6130, level_data)->multiplayer_levels, 0, s_multiplayer_ui_level_definition);
			}

			if (string_list_index != NONE)
			{
				for (e_language language = (e_language)0; language < k_language_count; language++)
				{
					wchar_t name[256];
					wchar_t description[256];

					string_list_get_string_by_language(string_list_index, _string_id_name, language, name, NUMBEROF(name));
					string_list_get_string_by_language(string_list_index, _string_id_description, language, description, NUMBEROF(description));

					if (campaign_level)
					{
						ustrnzcpy(campaign_level->name[language], name, k_level_name_length);
						ustrnzcpy(campaign_level->description[language], description, k_level_description_length);
					}

					if (multiplayer_level)
					{
						ustrnzcpy(multiplayer_level->name[language], name, k_level_name_length);
						ustrnzcpy(multiplayer_level->description[language], description, k_level_description_length);
					}
				}
			}
		}
	}
}

bool scenario_write_patch_file(long scenario_index, unsigned long map_checksum)
{
	scenario *scenario = (struct scenario *)tag_get(SCENARIO_GROUP_TAG, scenario_index);
	e_scenario_type scenario_type = scenario->type;
	bool success = true;

	if (scenario_type == _scenario_type_solo || scenario_type == _scenario_type_multiplayer)
	{
		s_scenario_patch_file_header patch_header;
		s_scenario_patch_file patch;

		scenario_update_level_data(scenario);

		csmemset(&patch_header, 0, sizeof(patch_header));
		csmemset(&patch, 0, sizeof(patch));
		patch_header.version = k_scenario_patch_file_version;
		patch_header.patch_count = 1;
		patch.version = k_scenario_patch_file_version;
		patch.scenario_type = (e_scenario_type)scenario_type;
		patch.campaign_id = (e_campaign_id)NONE;
		patch.unknown10C = map_checksum;
		patch.map_id = (e_map_id)NONE;
		csstrnzcpy(patch.scenario_file, tag_get_name(scenario_index), sizeof(patch.scenario_file));

		s_scenario_level_data *level_data = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 6256, scenario)->level_data, 0, s_scenario_level_data);
		tag_reference *bitmap_reference = NULL;

		if (level_data)
		{
			if (level_data->campaign_levels.count > 0 && scenario_type == _scenario_type_solo)
			{
				s_campaign_ui_level_definition *level = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 6263, level_data)->campaign_levels, 0, s_campaign_ui_level_definition);

				patch.campaign_id = level->campaign_id;
				patch.map_id = level->map_id;
				csmemcpy(patch.name, level->name, sizeof(patch.name));
				csmemcpy(patch.description, level->description, sizeof(patch.description));
				bitmap_reference = &level->bitmap;
			}

			if (level_data->multiplayer_levels.count > 0 && scenario_type == _scenario_type_multiplayer)
			{
				s_multiplayer_ui_level_definition *level = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 6278, level_data)->multiplayer_levels, 0, s_multiplayer_ui_level_definition);

				patch.map_id = level->map_id;
				csmemcpy(patch.name, level->name, sizeof(patch.name));
				csmemcpy(patch.description, level->description, sizeof(patch.description));
				patch.flags.set_unsafe(level->flags.get_unsafe());
				csmemcpy(patch.maximum_teams, level->maximum_teams, sizeof(patch.maximum_teams));
				patch.sort_order = level->sort_order;
				bitmap_reference = &level->bitmap;
			}
		}

		if (bitmap_reference && resolve_tag_reference(bitmap_reference) && bitmap_reference->index != NONE)
		{
			bitmap_group *bitmap_group = (struct bitmap_group *)tag_get(BITMAP_GROUP_TAG, bitmap_reference->index);
			bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 6301, bitmap_group)->bitmaps, 0, bitmap_data);
			long pixel_index = 0;

			if (bitmap->width == k_level_bitmap_width && bitmap->height == k_level_bitmap_height)
			{
				for (long y = 0; y < k_level_bitmap_height; y++)
				{
					for (long x = 0; x < k_level_bitmap_width; x++)
					{
						if (pixel_index < k_level_bitmap_width * k_level_bitmap_height)
						{
							pixel32 const *pixel = (pixel32 const *)bitmap_2d_address(bitmap, (short)x, (short)y, 0);

							patch.bitmap_pixels[0][pixel_index] = *pixel;
							pixel_index++;
						}
						else
						{
							error(_error_silent, c_string_resource(2731).c_str());
						}
					}
				}
			}
			else
			{
				error(_error_silent, c_string_resource(2732).c_str(), c_string_converter(tag_get_name(bitmap_reference->index)).get_wide(), k_level_bitmap_width, k_level_bitmap_height);
			}
		}

		{
			unsigned long checksum = 0;

			patch.checksum = 0;
			crc_new(&checksum);
			crc_checksum_buffer(&checksum, &patch, sizeof(patch));
			patch.checksum = checksum;
		}

		if (success)
		{
			scenario_patch_file_write(tag_get_name(scenario_index), &patch_header, &patch);
		}
	}

	return success;
}

static bool scenario_patch_file_write(char const *scenario_name, s_scenario_patch_file_header const *patch_header, s_scenario_patch_file const *patch_file)
{
	bool success = false;
	unsigned long error_code;
	bool file_opened = false;
	s_file_reference file;
	c_static_string<260> file_path;

	file_path.print("%s", k_scenario_built_in_patch_file_path);
	file_reference_create_from_path(&file, file_path.get_string(), true);

	if (file_exists(&file))
	{
		file_path.print("%s%s.lvl", k_scenario_built_in_patch_file_path, tag_name_strip_path(scenario_name));
		file_reference_create_from_path(&file, file_path.get_string(), false);
		success = true;

		if (!file_exists(&file) || !file_read_only(&file))
		{
			if (file_exists(&file))
			{
				success = file_delete(&file);
			}

			if (success)
			{
				success = file_create(&file);
			}

			if (success)
			{
				success = file_open(&file, FLAG(_permission_write_bit), &error_code);
				file_opened = success;
			}

			if (success)
			{
				success = file_write(&file, sizeof(s_scenario_patch_file_header), patch_header);

				if (success)
				{
					success = file_write(&file, sizeof(s_scenario_patch_file), patch_file);
				}
			}

			if (file_opened)
			{
				file_close(&file);
			}

			if (success)
			{
				console_printf("exported patch file for %s.scenario", patch_file->scenario_file);
			}
		}
	}

	return success;
}
