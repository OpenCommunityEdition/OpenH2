#ifndef __ACTOR_DYNAMIC_FIRING_POSITION_H__
#define __ACTOR_DYNAMIC_FIRING_POSITION_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/firing_positions.h"
#include "math/real_math.h"

/* ---------- forward declarations */

struct object_marker;
struct s_data_array;

/* ---------- prototypes */

void actor_dynamic_firing_set_support_object(long actor_index, long object_index);
bool support_object_accessible(long actor_index, long object_index, bool currently_attached, bool check_pathfinding);
void dynamic_firing_set_discard(long actor_index);
void actor_dynamic_firing_positions_update(long actor_index);
void dynamic_firing_sets_initialize(void);
void dynamic_firing_sets_initialize_for_new_map(void);
void dynamic_firing_sets_dispose_from_old_map(void);
void dynamic_firing_set_handle_deleted_object(long deleted_object_index);
firing_position_definition *dynamic_firing_position_ref_get_definition(firing_position_ref ref);
short object_get_dynamic_cover_points(long support_object_index, object_marker *markers, short *types, short max_points);
long dynamic_firing_set_find(long object_index, short type);
long dynamic_firing_set_new_cover_markers(long support_object_index);
void dynamic_firing_set_attach(long actor_index, long firing_set_index);
bool dynamic_firing_position_find_test_point(long actor_index, long firing_set_index, short position_index, short type, object_marker *marker, real_point3d *position_out, ai_point3d *ai_position_out, long *sector_out);
bool dynamic_firing_point_initialize(long firing_set_index, short position_index, short type, ai_point3d *position, long sector_index, real_vector3d *forward);

/* ---------- globals */

extern s_data_array *dynamic_firing_set_data;

#endif // __ACTOR_DYNAMIC_FIRING_POSITION_H__
