#ifndef __SCENERY_H__
#define __SCENERY_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "objects/objects.h"

/* ---------- constants */

enum
{
	_scenery_self_animated_idle_bit = 0,
	_scenery_detached_from_physics_bit
};

enum
{
	_scenery_lightmapping_policy_per_vertex = 0,
	_scenery_lightmapping_policy_per_pixel,
	_scenery_lightmapping_policy_dynamic
};

/* ---------- forward declarations */

enum string_id;
struct object_placement_data;
struct real_matrix4x3;
struct s_scenario_scenery;

/* ---------- types */

struct _scenery_datum
{
	unsigned long flags;
	short pathfinding_object_index;
	short pathfinding_policy;
	long lightmap_object_index;
	long animation_relative_object_index;
};

struct scenery_datum
{
	long definition_index;
	_object_datum object;
	_scenery_datum scenery;
};

/* ---------- macros */

#define scenery_get(index) ((scenery_datum *)object_get_and_verify_type(index, _object_mask_scenery))

/* ---------- prototypes */

void scenery_initialize_for_new_structure_bsp(long scenery_index);
short scenery_pathfinding_policy(long scenery_definition_index, s_scenario_scenery *scenery_placement);
void scenery_place(long scenery_index, s_scenario_scenery *scenario_scenery);
bool scenery_new(long object_index, object_placement_data *data, bool *out_of_memory);
void scenery_delete(long scenery_index);
void scenery_detach_from_physics(long scenery_index);
bool scenery_update(long scenery_index);
void scenery_preprocess_root_node_matrix(long object_index, real_matrix4x3 *node_matrix);
void scenery_animation_start(long scenery_index, long animation_graph_index, string_id animation_name_id);
void scenery_animation_start_relative(long scenery_index, long animation_graph_index, string_id animation_name_id, long relative_object_index);
void scenery_animation_start_loop(long scenery_index, long animation_graph_index, string_id animation_name_id);
void scenery_animation_start_relative_loop(long scenery_index, long animation_graph_index, string_id animation_name_id, long relative_object_index);
void scenery_animation_start_at_frame(long scenery_index, long animation_graph_index, string_id animation_name_id, short frame_index);
void scenery_animation_start_idle(long scenery_index);
short scenery_animation_get_ticks_remaining_for_scripting(long scenery_index);
bool scenery_is_fixed_rigid_body(long scenery_index);
bool scenery_has_physics_model(long scenery_index);
long scenery_get_mopp_index(long scenery_index);
short scenery_lightmapping_policy(long scenery_index);

#endif // __SCENERY_H__
