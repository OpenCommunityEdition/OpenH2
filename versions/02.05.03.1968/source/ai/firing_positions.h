#ifndef __FIRING_POSITIONS_H__
#define __FIRING_POSITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"
#include "memory/static_arrays.h"

/* ---------- constants */

enum
{
	_firing_point_evaluation_mode_fight = 0,
	_firing_point_evaluation_mode_panic,
	_firing_point_evaluation_mode_cover,
	_firing_point_evaluation_mode_uncover,
	_firing_point_evaluation_mode_guard,
	_firing_point_evaluation_mode_pursue,
	_firing_point_evaluation_mode_avoid,
	_firing_point_evaluation_mode_vehicle_cover,
	_firing_point_evaluation_mode_postsearch,
	NUMBER_OF_FIRING_POINT_EVALUATION_MODES
};

enum
{
	_firing_position_attack_vector_friend = 0,
	_firing_position_attack_vector_friend_player,
	_firing_position_attack_vector_dangerous_enemy,
	NUMBER_OF_FIRING_POSITION_ATTACK_VECTOR_TYPES
};

enum
{
	_evaluator_pathfinding = 0,
	_evaluator_pursuit_walkdistance,
	_evaluator_pursuit_targetdistance,
	_evaluator_pursuit_targethint,
	_evaluator_pursuit_visible,
	_evaluator_pursuit_examined_us,
	_evaluator_pursuit_examined_total,
	_evaluator_pursuit_available,
	_evaluator_panic_walkdistance,
	_evaluator_panic_targetdistance,
	_evaluator_panic_closetotarget,
	_evaluator_guard_walkdistance,
	_evaluator_attack_weaponrange,
	_evaluator_attack_idealrange,
	_evaluator_attack_visible,
	_evaluator_attack_dangerousenemy,
	_evaluator_combatmove_walkdistance,
	_evaluator_combatmove_lineoffire,
	_evaluator_hide_cover,
	_evaluator_hide_exposed,
	_evaluator_uncover_pre_evaluate,
	_evaluator_uncover_visible,
	_evaluator_uncover_blocked,
	_evaluator_previously_discarded,
	_evaluator_danger_zone,
	_evaluator_move_into_danger_zone,
	_evaluator_3d_path_available,
	_evaluator_point_avoidance,
	_evaluator_directional_driving,
	_evaluator_guard_area,
	_evaluator_favor_former_firing_position,
	_evaluator_hide_pre_evaluation,
	_evaluator_pursuit,
	_evaluator_pursuit_area_discarded,
	_evaluator_flag_preferences,
	_evaluator_combatmove_lineoffire_occluded,
	_evaluator_attack_same_frame_of_reference,
	_evaluator_wall_leanable,
	_evaluator_cover_near_friends,
	_evaluator_combat_move_near_follow_unit,
	_evaluator_goal_preferences
};

enum
{
	MAXIMUM_FIRING_POSITIONS_PER_ZONE = 512,
	MAXIMUM_FIRING_POSITION_INFLUENCE_POINTS = 32,
	MAXIMUM_FIRING_POSITION_ATTACK_VECTORS = 32,
	NUMBER_OF_DISCARDED_FIRING_POSITIONS_PER_ACTOR = 4
};

/* ---------- macros */

#define FIRING_POSITION_REF_RAW(ref) (*(long const *)&(ref))
#define fp_ref_equals(ref1, ref2) (FIRING_POSITION_REF_RAW(ref1) == FIRING_POSITION_REF_RAW(ref2))

/* ---------- types */

/* source_index is a zone */
struct firing_position_ref
{
	short firing_position_index;
	short source_index;
};

struct firing_position_definition
{
	real_point3d position;
	short area_index;
	short cluster_index;
	long owner_actor_index;
	long sector_index;
};

struct panic_evaluation_data
{
	bool forced_to_flee;
	real panic_minimum_distance;
	real panic_minimum_target_distance;
};

struct pursue_evaluation_data
{
	long orphan_prop_index;
	long last_perceived_time;
	bool tenacious;
};

struct cover_evaluation_data
{
	bool allow_occluded_points;
};

union evaluation_data
{
	panic_evaluation_data panic;
	pursue_evaluation_data pursue;
	cover_evaluation_data cover;
};

struct firing_position_influence_point
{
	real radius;
	real_point3d point;
};

struct firing_position_attack_vector
{
	short type;
	real_point3d point;
	real_vector3d vector;
};

struct firing_position_evaluation_context
{
	short evaluation_mode;
	evaluation_data evaluation_data;
	bool allow_rejected_positions;
	bool allow_outside_range;
	real maximum_allowable_range;
	real maximum_search_range;
	bool specific_target_enable;
	real_point3d specific_target_point;
	long specific_target_sector_index;
	short specific_target_cluster_index;
	bool attractor_enable;
	real attractor_weight;
	real attractor_radius;
	bool find_path_direction_from_actor;
	bool use_last_visible_target_position;
	bool find_path_distance_to_target;
	bool find_path_direction_from_target;
	bool flying;
	bool directional_driving;
	bool directional_driving_cannot_stop;
	unsigned long preferred_groups;
	real preferred_weight;
	long influence_point_count;
	firing_position_influence_point influence_point[MAXIMUM_FIRING_POSITION_INFLUENCE_POINTS];
	short attack_vector_count;
	short friend_attack_vector_count;
	short dangerous_enemy_attack_vector_count;
	firing_position_attack_vector attack_vectors[MAXIMUM_FIRING_POSITION_ATTACK_VECTORS];
	bool has_gun_offset_stand;
	real_vector3d gun_offset_stand;
	bool has_target;
	real target_current_distance;
	real_point3d target_point;
	real_point3d target_head_position;
	real_point3d target_line_of_sight_position;
	bool target_line_of_sight_optional;
	long target_ignore_object_index;
	long target_pathfinding_surface_index;
	long target_pathfinding_sector_index;
	real_point3d target_pathfinding_point;
	short target_cluster_index;
	long target_prop_index;
	bool target_has_hint_vector;
	real_vector3d target_hint_vector;
	real target_danger_radius;
	bool post_evaluation_bounded;
	real post_evaluation_bound;
	long target_distance_min;
	long target_distance_max;
	bool guard_area_valid;
	short guard_zone_index;
	short guard_area_index;
	bool former_position_valid;
	firing_position_ref former_position_index;
#ifdef DEBUG
	short debug_encounter_count;
	short debug_considered_count;
	short debug_valid_count;
	short debug_nonrejected_count;
	short debug_post_eval_count;
	short debug_skipped_count;
#endif
};

struct firing_position
{
	firing_position_definition *definition;
	firing_position_ref original_index;
	short line_of_sight;
	real path_distance_from_actor;
	real_vector3d path_direction_from_actor;
	real path_distance_to_target;
	real path_closest_approach_to_target;
	real_vector3d path_direction_from_target;
	real linear_distance_squared_to_target;
	bool valid;
	bool rejected;
	real pre_evaluation;
	real evaluation;
};

struct actor_discarded_firing_position
{
	bool temporary;
	firing_position_ref index;
};

#endif // __FIRING_POSITIONS_H__
