#ifndef __SCENARIO_DEFINITIONS_H__
#define __SCENARIO_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "scenario/scenario.h"
#include "scenario/scenario_constants.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	MAXIMUM_CHILD_SCENARIOS_PER_SCENARIO = 16,
	MAXIMUM_FUNCTIONS_PER_SCENARIO = 32,
	MAXIMUM_ENVIRONMENT_OBJECTS_PER_SCENARIO = 4096,
	MAXIMUM_SCENARIO_PLAYERS_PER_BLOCK = 256,
	MAXIMUM_SCENARIO_NETGAME_FLAGS_PER_SCENARIO = 200,
	MAXIMUM_SCENARIO_NETGAME_EQUIPMENT_PER_SCENARIO = 200,
	MAXIMUM_SCENARIO_STARTING_EQUIPMDNG_PER_SCENARIO = 200,
	MAXIMUM_DECALS_PER_SCENARIO = 65536,
	MAXIMUM_DECAL_PALETTES_PER_SCENARIO = 128,
	MAXIMUM_CUTSCENE_FLAGS_PER_SCENARIO = 512,
	MAXIMUM_CUTSCENE_CAMERA_POINTS_PER_SCENARIO = 512,
	MAXIMUM_CUTSCENE_TITLES_PER_SCENARIO = 64,
	MAXIMUM_STRUCTURE_BSPS_PER_SCENARIO = 16,
	MAXIMUM_EDITOR_COMMENTS = 1024,
	MAXIMUM_EDITOR_COMMENT_LENGTH = 16384,
	MAXIMUM_EDITOR_SCENARIO_DATA_SIZE = 65536
};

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

/* ---------- types */

struct scenario_child_scenario_reference
{
	tag_reference scenario;
	long unused[4];
};

struct scenario_sky_reference
{
	tag_reference sky;
};

struct scenario_function
{
	unsigned long flags;
	char name[32];
	real period;
	short scale_period_by_function_index;
	short function;                               /* global_periodic_functions_enum */
	short scale_function_by_function_index;
	short wobble_function;
	real wobble_period;
	real wobble_magnitude;
	real square_wave_threshold;
	short step_count;
	short map_to;                                 /* global_transition_functions_enum */
	short sawtooth_count;
	word pad0;
	short scale_result_by_function_index;
	short bounds_mode;
	real lower_bound;
	real upper_bound;
	long unused0;
	word pad1;
	short turn_off_with_function_index;
	long unused1[8];
};

struct scenario_comment
{
	real_point3d position;
	long unused[4];
	tag_data comment;
};

struct scenario_detail_object_collection_palette_entry
{
	tag_reference collection;
	long unused[8];
};

struct scenario_cluster_background_sound
{
	short palette_index;
	word pad;
};

struct scenario_cluster_sound_environment
{
	short palette_index;
	word pad;
};

struct scenario_cluster_point
{
	real_point3d centroid;
};

/* What the designers choose for the clusters of a structure. It outlives a new import of the structure. */
struct scenario_cluster_data
{
	tag_reference structure_bsp;
	tag_block background_sounds;                  /* scenario_cluster_background_sound */
	tag_block sound_environments;                 /* scenario_cluster_sound_environment */
	unsigned long structure_bsp_checksum;
	tag_block cluster_centroids;                  /* scenario_cluster_point */
};

/* ---------- prototypes */

tag_block *scenario_environment_object_find_object_block(long tag_index, scenario_environment_object const *environment_object);

/* ---------- globals */

#ifdef TAG_BUILD
extern tag_block_definition scenario_object_names_block;
extern tag_block_definition scenario_players_block;
extern tag_block_definition scenario_trigger_volume_block;
extern tag_block_definition scenario_decal_palette_block;
extern tag_block_definition scenario_decals_block;
extern tag_block_definition scenario_cutscene_flag_block;
extern tag_block_definition scenario_cutscene_camera_point_block;
extern tag_block_definition scenario_structure_bsp_reference_block;
extern tag_block_definition scenario_environment_object_block;
extern tag_block_definition scenario_cluster_background_sounds_block;
extern tag_block_definition scenario_cluster_sound_environments_block;
extern tag_block_definition scenario_cluster_points_block;
extern tag_block_definition scenario_cluster_data_block;
extern tag_reference_definition structure_bsp_reference_non_resolving;
extern tag_reference_definition structure_lightmap_reference_non_resolving;
extern tag_group scenario_group;
#endif

#endif // __SCENARIO_DEFINITIONS_H__
