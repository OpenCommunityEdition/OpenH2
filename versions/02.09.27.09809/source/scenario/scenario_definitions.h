#ifndef __SCENARIO_DEFINITIONS_H__
#define __SCENARIO_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

/* s_static_spawn_zone_data.relevant_games */
enum
{
	_static_spawn_zone_slayer_bit = 0,
	_static_spawn_zone_oddball_bit,
	_static_spawn_zone_king_bit,
	_static_spawn_zone_ctf_bit,
	_static_spawn_zone_race_bit,
	_static_spawn_zone_headhunter_bit,
	_static_spawn_zone_juggernaut_bit,
	_static_spawn_zone_territories_bit
};

/* s_static_spawn_zone_data.flags */
enum
{
	_static_spawn_zone_disabled_if_flag_home_bit = 0,
	_static_spawn_zone_disabled_if_flag_away_bit,
	_static_spawn_zone_disabled_if_bomb_home_bit,
	_static_spawn_zone_disabled_if_bomb_away_bit
};

/* ---------- types */

struct s_dynamic_spawn_zone_overload
{
	short dynamic_zone_type;
	short pad;
	real inner_radius;
	real outer_radius;
	real weight;
};

struct s_static_spawn_zone_data
{
	string_id name;
	unsigned long relevant_team_designators;
	unsigned long relevant_games;
	unsigned long flags;
};

struct s_static_spawn_zone
{
	s_static_spawn_zone_data data;
	real_point3d position;
	real lower_height;
	real upper_height;
	real inner_radius;
	real outer_radius;
	real weight;
};

struct s_scenario_spawn_data
{
	real dynamic_spawn_lower_height;
	real dynamic_spawn_upper_height;
	real game_object_reset_height;
	long unused[15];
	tag_block dynamic_spawn_overloads;            /* s_dynamic_spawn_zone_overload */
	tag_block scenario_respawn_zones;             /* s_static_spawn_zone */
	tag_block scenario_initial_spawn_zones;       /* s_static_spawn_zone */
};

#ifdef TAG_BUILD

/* scenario_function.flags */
enum
{
	_scenario_function_scripted_bit = 0,
	_scenario_function_invert_bit,
	_scenario_function_additive_bit,
	_scenario_function_always_active_bit,
	NUMBER_OF_SCENARIO_FUNCTION_FLAGS
};

/* scenario_function.bounds_mode */
enum
{
	_scenario_function_bounds_mode_clip = 0,
	_scenario_function_bounds_mode_clip_and_normalize,
	_scenario_function_bounds_mode_scale_to_fit,
	NUMBER_OF_SCENARIO_FUNCTION_BOUNDS_MODES
};

struct scenario_function
{
	unsigned long flags;
	char name[32];
	real period;
	short scale_period_by_index;
	short function;
	short scale_function_by_index;
	short wobble_function;
	real wobble_period;
	real wobble_magnitude;
	real square_wave_threshold;
	short step_count;
	short map_to;
	short sawtooth_count;
	word pad0;
	short scale_result_by_index;
	short bounds_mode;
	real bounds[2];
	long unused0;
	word pad1;
	short turn_off_with_index;
	long unused1[8];
};

struct scenario_child_scenario_reference
{
	tag_reference scenario;
	long unused[4];
};

struct editor_comment_definition
{
	real_point3d position;
	long type;
	char name[32];
	char comment[256];
};

/* A cluster's index into one of the palettes. */
struct s_scenario_cluster_property
{
	short palette_index;
	word pad;
};

struct s_scenario_cluster_data
{
	tag_reference structure_bsp;
	tag_block background_sounds;                  /* s_scenario_cluster_property */
	tag_block sound_environments;                 /* s_scenario_cluster_property */
	long structure_bsp_checksum;
	tag_block cluster_centroids;                  /* real_point3d */
	tag_block weather_properties;                 /* s_scenario_cluster_property */
	tag_block atmospheric_fog_properties;         /* s_scenario_cluster_property */
};

struct s_scenario_decorator_palette_entry
{
	tag_reference decorator_set;
};

struct s_scenario_structure_bsp_spherical_harmonic_lighting
{
	tag_reference structure_bsp;
	tag_block lighting_points;                    /* real_point3d */
};

/* scenario.old_structure_physics, the name is the original's */
struct s_here_but_for_the_grace_of_god_go_this_poor_soul
{
	tag_data mopp_code;
	tag_block environment_object_identifiers;     /* c_object_identifier */
	long unused;
	real_point3d mopp_bounds_minimum;
	real_point3d mopp_bounds_maximum;
};

struct s_scenario_level_data
{
	tag_reference level_strings;
	tag_block campaign_levels;                    /* s_campaign_ui_level_definition */
	tag_block multiplayer_levels;                 /* s_multiplayer_ui_level_definition */
};

/* What scenarios had before the objects of the structure bsp became objects of the scenario. */
struct scenario_environment_object
{
	short structure_bsp_index;
	short object_type;
	long unique_id;
	long unused0;
	unsigned long object_definition_tag;
	long object_index;
	long unused1[11];
};

/* ---------- prototypes */

bool scenario_write_patch_file(long scenario_index);
bool scenario_write_patch_file_for_global_scenario(void);
void scenario_attach_structure_bsp(long scenario_index, long structure_bsp_index, short structure_bsp_reference_index);

#endif // TAG_BUILD

#endif // __SCENARIO_DEFINITIONS_H__
