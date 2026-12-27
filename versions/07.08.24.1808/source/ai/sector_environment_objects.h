#ifndef __SECTOR_ENVIRONMENT_OBJECTS_H__
#define __SECTOR_ENVIRONMENT_OBJECTS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "objects/object_types.h"
#include "scenario/scenario.h"

#ifdef TAG_BUILD
/* ---------- constants */

enum
{
	k_maximum_runtime_environment_objects = 2000
};

/* ---------- forward declarations */

struct pathfinding_data;

/* ---------- types */

struct environment_object_bounds
{
	bool valid;
	real_rectangle3d bounds;
};

#endif
/* ---------- prototypes */

void environment_objects_fix_runtime_references(scenario *scenario, short bsp_index);
short environment_object_get_object_ref_index(long runtime_object_index);
long find_runtime_environment_objects(scenario *scenario, long *out_runtime_object_indices, long maximum_object_count);
#ifdef TAG_BUILD
void environment_objects_initialize_pathfinding(scenario *scenario, short bsp_index, long const *object_indices, long object_count);
bool generate_sectors_from_environment_objects(scenario *scenario, short structure_index, long const *object_indices, long object_count);
bool generate_intersection_links(scenario *scenario, short structure_bsp_index, long const *object_indices, long object_count);
void mark_interior_sectors(void);
e_object_type environment_object_get_type(scenario *scenario, short index);
short environment_object_get_placement_index(scenario *scenario, short index);
bool sector_inside_environment_object(short object_index, long sector_index);
void environment_objects_fix_sector_indices(pathfinding_data *pf_data, long *sector_indices);
void generate_pathfinding_hints(pathfinding_data *pf_data);
bool environment_objects_pathfinding_possible(scenario *scenario, short bsp_index);

/* ---------- globals */

extern bool *g_environment_object_used;
extern long *g_environment_object_first_sector_index;
extern long *g_environment_object_last_sector_index;
extern short *g_environment_object_pathfinding_policy;
extern environment_object_bounds *g_environment_object_bounds;
#endif

#endif // __SECTOR_ENVIRONMENT_OBJECTS_H__
