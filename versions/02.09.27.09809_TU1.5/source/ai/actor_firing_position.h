#ifndef __ACTOR_FIRING_POSITION_H__
#define __ACTOR_FIRING_POSITION_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/firing_positions.h"
#include "math/real_math.h"

/* ---------- forward declarations */

struct path_state;

/* ---------- prototypes */

unsigned long firing_position_ref_hash_function(void const *key);
bool firing_position_ref_hash_compare(void const *key1, void const *key2);
bool actor_nearby_firing_positions(long actor_index, ai_point3d *test_point, long test_sector_index, real desired_distance, real desired_path_distance);
firing_position_ref actor_select_firing_position(long actor_index, firing_position_evaluation_context *evaluation_context, firing_position *best_firing_position, long *current_owner, path_state *area_path_state, bool *area_path_state_valid);
firing_position_ref actor_active_select_firing_position(long actor_index, firing_position_evaluation_context *evaluation_context, firing_position *best_firing_position, long *current_owner, path_state *area_path_state, bool *area_path_state_valid);
bool actor_firing_position_force_evaluation(long actor_index, firing_position_ref fp_ref, firing_position_evaluation_context *evaluation_context);
short actor_get_available_firing_positions(long actor_index, firing_position *fp_array, long max_firing_positions, firing_position_evaluation_context *evaluation_context);
bool firing_position_valid(long actor_index, firing_position_ref firing_position_index, bool goal_points_only);
firing_position_ref actor_change_firing_position(long actor_index, firing_position_ref firing_position_index, long previous_owner, path_state *cached_path_state, bool cached_path_state_valid);
firing_position_ref actor_change_firing_position(long actor_index, firing_position_ref firing_position_index, long previous_owner, path_state *cached_path_state, bool cached_path_state_valid, bool start_moving);
void actor_set_current_firing_position(long actor_index, firing_position_ref fpindex);
void actor_discard_firing_position(long actor_index, firing_position_ref firing_position_index, bool temporary);
bool actor_firing_position_discarded(long actor_index, firing_position_ref firing_position_index);
void actor_clear_discarded_firing_positions(long actor_index, bool clear_temporary_only);
firing_position_definition *firing_position_ref_get_definition(firing_position_ref ref);
short firing_position_get_area(firing_position_ref ref);
bool firing_position_get_perch_entry(firing_position_ref firing_position_index, real_point3d *point_ref, real_vector3d *alignment_ref);
bool firing_position_get_landing_point(firing_position_ref firing_position_index, real_point3d *point_ref, real_vector3d *alignment_ref);
bool verify_firing_position(short zone_index, short firing_position_index, bool verbose);

/* ---------- globals */

extern firing_position_ref FP_REF_NONE;

#endif // __ACTOR_FIRING_POSITION_H__
