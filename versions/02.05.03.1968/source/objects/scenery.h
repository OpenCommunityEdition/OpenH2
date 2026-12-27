#ifndef __SCENERY_H__
#define __SCENERY_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "objects/objects.h"

/* ---------- constants */

enum
{
	_scenery_self_animated_idle_bit = 0
};

/* ---------- forward declarations */

struct s_scenario_scenery;
struct scenario;
union real_vector3d;

/* ---------- types */

struct _scenery_datum
{
	unsigned long flags;
	short pathfinding_object_index;
	short rigid_body_index;
	long lightmap_object_index;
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

void scenery_initialize(void);
void scenery_initialize_for_new_map(void);
void scenery_dispose_from_old_map(void);
void scenery_dispose(void);
bool scenery_pathfindable(scenario *scenario, s_scenario_scenery *scenario_scenery);
void scenery_place(long scenery_index, s_scenario_scenery *scenario_scenery);
bool scenery_new(long object_index);
void scenery_delete(long scenery_index);
void scenery_animation_idle(long scenery_index);
bool scenery_update(long scenery_index);
void scenery_animation_start(long scenery_index, long animation_graph_index, char const *animation_name);
void scenery_animation_start_at_frame(long scenery_index, long animation_graph_index, char const *animation_name, short frame_index);
short scenery_get_animation_time(long scenery_index);
void scenery_accelerate(long object_index, real_vector3d const *velocity);

#endif // __SCENERY_H__
