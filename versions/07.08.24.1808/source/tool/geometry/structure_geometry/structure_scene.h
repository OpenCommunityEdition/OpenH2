#ifndef __STRUCTURE_SCENE_H__
#define __STRUCTURE_SCENE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "memory/array.h"

/* ---------- constants */

/* structure_poop_instance.pathfinding_policy, from the start of the instance's name */
enum
{
	_structure_poop_pathfinding_policy_cutout = 0,
	_structure_poop_pathfinding_policy_static,    /* + */
	_structure_poop_pathfinding_policy_none       /* - */
};

/* structure_poop_instance.lightmapping_policy */
enum
{
	_structure_poop_lightmapping_policy_by_size = 0,
	_structure_poop_lightmapping_policy_per_pixel, /* ! */
	_structure_poop_lightmapping_policy_per_vertex /* ? */
};

/* ---------- types */

class error_report_state;
class intermediate_geometry;
class intermediate_scene;

/* A poop is an instanced geometry of the structure. */
struct structure_poop_definition
{
	structure_poop_definition();
	~structure_poop_definition();

	wchar_t name[256];
	real_orientation orientation;
	intermediate_geometry *render_geometry;
	intermediate_geometry *collision_geometry;
	intermediate_geometry *physics_geometry;
};

struct structure_poop_instance
{
	bool not_in_lightprobes;                      /* ^ */
	wchar_t name[256];
	long definition_index;
	long pathfinding_policy;
	long lightmapping_policy;
	real_orientation orientation;
};

struct structure_scene
{
	bool build(intermediate_scene const *scene, intermediate_geometry *geometry, error_report_state *error_state);

	array_template<structure_poop_definition> poop_definitions;
	array_template<structure_poop_instance> poop_instances;
};

#endif // __STRUCTURE_SCENE_H__
