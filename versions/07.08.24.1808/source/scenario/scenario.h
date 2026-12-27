#ifndef __SCENARIO_H__
#define __SCENARIO_H__
#pragma once

/* ---------- headers */

#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

/* a variable: the compiler does not take it for a constant in the table of the fields of a scenario */
static long const k_maximum_scenario_object_types = 32;

enum e_scenario_type
{
	_scenario_type_invalid = NONE,
	_scenario_type_solo = 0,
	_scenario_type_multiplayer,
	_scenario_type_main_menu,
	_scenario_type_multiplayer_shared,
	_scenario_type_single_player_shared,
	k_scenario_type_count
};

/* scenario_cutscene_camera_point.type */
enum e_scenario_camera_type
{
	_scenario_camera_type_target_relative = 0,
	_scenario_camera_type_ignore_target_orientation,
	_scenario_camera_type_dolly,
	_scenario_camera_type_ignore_target_updates,
	k_number_of_scenario_camera_types
};

/* scenario.flags */
enum
{
	_scenario_cortana_hack_bit = 0,
	_scenario_always_draw_sky_bit,
	_scenario_dont_strip_pathfinding_bit,
	_scenario_symmetrical_multiplayer_map_bit,
	_scenario_quick_load_bit,
	_scenario_characters_use_weapons_from_previous_mission_bit,
	_scenario_lightmaps_smooth_palettes_with_neighbors_bit,
	_scenario_snap_to_white_at_start_bit,
	k_number_of_scenario_flags
};

/* scenario_structure_bsp_reference.flags */
enum
{
	_scenario_structure_bsp_default_sky_enabled_bit = 0,
	k_number_of_scenario_structure_bsp_flags
};

enum
{
	k_maximum_starting_weapons = 2
};

/* ---------- macros */

#ifndef DEBUG
#define global_scenario_get() (::global_scenario)
#define global_scenario_try_and_get() (::global_scenario)
#define global_structure_bsp_get() (::global_structure_bsp)
#define global_collision_bsp_get() (::global_collision_bsp)
#define global_bsp3d_get() (::global_bsp3d)
#define global_structure_lightmap_get() (::global_structure_lightmap)
#define scenario_get_game_globals() (::global_game_globals)
#define scenario_try_and_get_game_globals() (::global_game_globals)
#endif

/* ---------- types */

struct location
{
	long leaf_index;
	short cluster_index;
	short structure_bsp_index;
};

/* The comments name the type of the elements of a block, or the group of a reference. */
struct scenario
{
	tag_reference old_structure_bsp_reference;    /* of scenarios from before the block of references */
	tag_block sky_references;                     /* tag_reference 'sky ' */
	c_enum<e_scenario_type, short, _scenario_type_solo, k_scenario_type_count> type;
	word flags;
	tag_block scenario_references;
	real local_north;
	tag_block predicted_ui_resources;
	tag_block functions;
	tag_data editor_scenario_data;
	tag_block comments;
	tag_block environment_objects;

	tag_block object_names;                       /* scenario_object_name */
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

	tag_block starting_profiles;
	tag_block players;                            /* scenario_player */
	tag_block trigger_volumes;                    /* scenario_trigger_volume */
	tag_block recorded_animations;
	tag_block netgame_flags;                      /* scenario_netpoint */
	tag_block netgame_equipment;
	tag_block starting_equipment;
	tag_block bsp_switch_trigger_volumes;         /* scenario_bsp_switch_trigger_volume */
	tag_block decals;
	tag_block decal_palette;                      /* scenario_decal_palette_entry */
	tag_block detail_object_collection_palette;

	tag_block ai_style_palette;                   /* tag_reference 'styl' */
	tag_block ai_squad_groups;
	tag_block ai_squads;
	tag_block ai_zones;
	tag_block ai_mission_dialogue_scenes;
	tag_block ai_character_palette;               /* tag_reference 'char' */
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

	tag_block cutscene_flags;                     /* scenario_cutscene_flag */
	tag_block cutscene_camera_points;             /* scenario_cutscene_camera_point */
	tag_block cutscene_chapter_titles;
	tag_reference custom_object_names;
	tag_reference chapter_title_text;
	tag_reference hud_messages;

	tag_block structure_bsp_references;           /* scenario_structure_bsp_reference */
	tag_block scenario_resources;
	tag_block old_structure_physics;
	tag_block hs_unit_seats;
	tag_block kill_trigger_volumes;               /* s_scenario_kill_trigger_volume */
	tag_block hs_syntax_datums;
	tag_block ai_orders;
	tag_block ai_triggers;

	/* the game uses the copies in the structure bsps */
	tag_block background_sound_palette;
	tag_block sound_environment_palette;
	tag_block weather_palette;
	tag_block cluster_palettes_unused[5];
	tag_block cluster_data;

	long next_object_identifier_salts[k_maximum_scenario_object_types];
	tag_block spawn_data;
	tag_reference sound_effect_collection;
	tag_block crates;
	tag_block crate_palette;
	tag_reference global_lighting;
	tag_block atmospheric_fog_palette;            /* s_scenario_atmospheric_fog_palette_entry */
	tag_block planar_fog_palette;                 /* s_scenario_planar_fog_palette_entry */
	tag_block ai_flocks;
	tag_reference subtitles;
	tag_block decorators;
	tag_block creatures;
	tag_block creature_palette;
	tag_block decorator_palette;                  /* tag_reference 'DECR' */
	tag_block bsp_switch_transition_volumes;      /* s_scenario_bsp_switch_transition_volume */
	tag_block structure_bsp_lighting;
	tag_block editor_folders;
	tag_block level_data;
	tag_reference game_engine_strings;
	long pad2[2];
	tag_block ai_mission_dialogue;                /* tag_reference 'mdlg' */
	tag_reference objectives;
	tag_block interpolators;                      /* s_scenario_interpolator */
	tag_block shared_references;
	tag_block screen_effect_references;           /* s_scenario_screen_effect_reference */
	tag_block simulation_definition_table;
};

struct scenario_structure_bsp_reference
{
	long offset;
	long size;
	void *address;
	unsigned long unused[1];
	tag_reference structure_bsp;
	tag_reference structure_lightmap;
	long unused_lightmap_settings[7];
	word flags;
	word pad0;
	short default_sky_index;
	word pad1;
};

struct scenario_object_name
{
	char name[32];
	short runtime_object_type;
	short runtime_scenario_datum_index;
};

struct scenario_player
{
	real_point3d position;
	real facing;
	short team_index;
	short bsp_index;
	short game_types[4];
	short spawn_types[4];
	string_id unused_names[2];
	short campaign_player_type;
	word pad[3];
};

/* A netgame flag: a flag stand, hill corner, teleporter and so on. */
struct scenario_netpoint
{
	real_point3d position;
	real facing;
	short type;
	short team_index;
	short identifier;
	word flags;
	string_id spawn_object_name;
	string_id spawn_marker_name;
};

/* A box. Its position is relative to a node of an object when it has one. */
struct scenario_trigger_volume
{
	string_id name;
	short object_name_index;
	short runtime_node_index;
	string_id node_name;
	real_vector3d forward;
	real_vector3d up;
	real_point3d position;
	real_vector3d extents;
	real runtime_radius;
	short kill_trigger_volume_index;
	short editor_folder_index;
};

struct scenario_bsp_switch_trigger_volume
{
	short trigger_volume_index;
	short source_bsp_index;
	short destination_bsp_index;
	/* 0 and 1: where the players come from and go to */
	short cutscene_flag_indices[4];
};

struct s_scenario_screen_effect_reference
{
	long unused[4];
	tag_reference screen_effect;
	string_id primary_input_name;
	string_id secondary_input_name;
	short runtime_primary_input_interpolator_index;
	short runtime_secondary_input_interpolator_index;
};

struct scenario_decal_palette_entry
{
	tag_reference reference;
};

#ifdef TAG_BUILD
struct scenario_detail_object_collection_palette_entry
{
	tag_reference collection;
	long unused[8];
};

#endif
struct starting_weapon_info
{
	tag_reference weapon;
	short rounds_loaded;
	short rounds_total;
};

struct scenario_starting_profile
{
	char name[32];
	real starting_health_damage;
	real starting_shield_damage;
	starting_weapon_info starting_weapons[k_maximum_starting_weapons];
	byte starting_grenade_counts[4];
};

struct scenario_cutscene_flag
{
	unsigned long flags;
	char name[32];
	real_point3d position;
	real_euler_angles2d facing;
};

struct scenario_cutscene_camera_point
{
	word flags;
	short type;
	char name[32];
	long pad;
	real_point3d position;
	real_euler_angles3d orientation;
};

struct s_scenario_cutscene_title
{
	string_id name;
	rectangle2d bounds;
	short justification;
	short font;
	pixel32 foreground_color;
	pixel32 shadow_color;
	real fade_in_time;
	real up_time;
	real fade_out_time;
};

/* bsp_index_key is made of the indices of both bsps, see object_placement_bsp_index_key_from_bsp_indices. The block is sorted by it. */
struct s_scenario_bsp_switch_transition_volume
{
	long bsp_index_key;
	short trigger_volume_index;
	word pad;
};

enum
{
	MAXIMUM_STARTING_EQUIPMENT_ITEM_COLLECTIONS = 5
};

struct scenario_starting_equipment
{
	unsigned long flags;
	short game_types[4];
	long unused1[12];
	tag_reference item_collections[MAXIMUM_STARTING_EQUIPMENT_ITEM_COLLECTIONS];
#ifdef TAG_BUILD
	tag_reference unused_item_collection;
	long unused2[12];
#else
	long unused2[14];
#endif
};

struct scenario_netgame_equipment
{
	unsigned long flags;
	short game_types[4];
	byte unknownC[0x2];
	short spawn_time;
	short respawn_on_empty_time;
	short respawn_timer_starts;
	char classification;
	byte unknown15[0x2B];
	real_point3d position;
	real_euler_angles3d orientation;
	tag_reference item_vehicle_collection;
	byte unknown60[0x30];
};

/* ---------- forward declarations */

struct _iobuf;
struct bsp3d;
class c_global_material_type;
struct collision_bsp;
union real_rgb_color;
struct s_game_globals;
struct s_sky_definition;
struct structure_bsp;
struct structure_lightmap;

/* ---------- prototypes */

void scenario_initialize(void);
void scenario_dispose(void);
void scenario_initialize_for_new_map(void);
void scenario_dispose_from_old_map(void);
void scenario_frame_update(real dt);
char const *scenario_get_path(void);
char const *scenario_get_structure_bsp_name(short structure_bsp_index);
char const *scenario_get_structure_bsp_path(short structure_bsp_index);
bool scenario_load(char const *name);
bool scenario_load_attempt(char const *name, long attempt, bool *done);
bool scenario_load_custom(wchar_t const *path, long attempt, bool *done);
void scenario_unload(void);
long global_structure_bsp_tag_index_get(void);
void scenario_location_clear(location *location);
bool scenario_location_valid(location *location);
void scenario_location_from_leaf(location *location, long leaf_index);
void scenario_location_from_cluster(location *location, long cluster_index);
void scenario_location_from_point(location *location, real_point3d const *point);
void scenario_location_from_line(struct location *location, struct location const *start_location, real_point3d const *start_point, real_point3d const *end_point);
bool scenario_location_deafening(location const *location);
bool scenario_illumination_at_point(real_point3d const *point, real_vector3d *surface_normal, real_vector3d *radiosity_vector, real_rgb_color *radiosity_color, real_rgb_color *diffuse_color);
bool scenario_ensure_point_within_world(real_point3d *point);
long scenario_leaf_index_from_point(real_point3d const *point);
long scenario_cluster_index_from_leaf_index(long leaf_index);
long scenario_get_sky_definition_index(short sky_index);
s_sky_definition *scenario_get_sky_definition(short sky_index, long *out_sky_definition_index);
bool scenario_test_pvs(short cluster_index0, short cluster_index1);
bool scenario_test_pas(short cluster_index0, short cluster_index1);
bool scenario_location_potentially_visible_local(location const *location);
bool scenario_location_potentially_visible(location const *location);
short scenario_object_name_index_from_string(scenario *scenario, char const *name);
bool scenario_location_underwater(location const *location, real_point3d const *position, c_global_material_type *optional_material_type);
real scenario_location_water_depth(location const *location, real_point3d const *position);
bool scenario_switch_initial_structure_bsp(short structure_bsp_index);
bool scenario_prepare_structure_bsp(short structure_bsp_index);
bool scenario_switch_structure_bsp(short structure_bsp_index);
short scenario_get_structure_bsp_reference_index_by_name(scenario const *scenario, char const *structure_bsp_name, bool strip_path);
bool scenario_trigger_volume_get_matrix(long trigger_volume_index, real_matrix4x3 *matrix);
bool scenario_trigger_volume_test_point(long trigger_volume_index, real_point3d const *position);
bool scenario_trigger_volume_test_object(long trigger_volume_index, long object_index);
long scenario_trigger_volume_return_objects(long trigger_volume_index);
long scenario_trigger_volume_return_objects_by_type(long trigger_volume_index, long type_mask);
void scenario_player_get_position_and_facing(scenario_player const *player, real_point3d *position, real *facing);
void scenario_netpoint_get_position_and_facing(long netpoint_index, real_point3d *position, real *facing);
char const *scenario_get_name(void);
void scenario_debug_to_file(_iobuf *file);
short global_structure_bsp_index_get(void);

#ifdef TAG_BUILD
void scenario_unload_level_only(void);
void scenario_set_name_on_reload(char const *name);
bool global_scenario_quick_load_get(void);
#endif

#ifdef DEBUG
e_scenario_type global_scenario_type_get(void);
e_scenario_type global_scenario_type_try_and_get(void);
scenario *global_scenario_get(void);
scenario *global_scenario_try_and_get(void);
structure_bsp *global_structure_bsp_get(void);
collision_bsp *global_collision_bsp_get(void);
bsp3d *global_bsp3d_get(void);
structure_lightmap *global_structure_lightmap_get(void);
s_game_globals *scenario_get_game_globals(void);
s_game_globals *scenario_try_and_get_game_globals(void);
#endif

/* ---------- globals */

extern long global_scenario_index;
#ifdef DEBUG
extern e_scenario_type global_scenario_type;
#endif
#ifdef TAG_BUILD
extern bool global_scenario_load_masterchief;
extern bool global_scenario_load_dervish;
extern bool global_scenario_load_multiplayer_characters;
#endif
extern scenario *global_scenario;
extern s_game_globals *global_game_globals;
extern short global_structure_bsp_index;
extern structure_bsp *global_structure_bsp;
extern structure_lightmap *global_structure_lightmap;
extern collision_bsp *global_collision_bsp;
extern bsp3d *global_bsp3d;

#endif // __SCENARIO_H__
