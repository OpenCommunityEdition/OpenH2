#ifndef __OLD_RENDER_DEBUG_H__
#define __OLD_RENDER_DEBUG_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

void render_debug_clients(void);
bool render_debug_lost_camera(void);

/* ---------- globals */

extern bool debug_structure_automatic;
extern bool debug_instanced_geometry_bounding_spheres;
extern bool debug_instanced_geometry_names;
extern long debug_leaf0_index;
extern long debug_leaf1_index;
extern long debug_leaf_connection_index;
extern long debug_cluster_index;
extern bool debug_vector_palette;
extern bool debug_permanent_decals;
extern bool debug_input;
extern bool debug_bsp;
extern bool debug_structure_surface_references;
extern bool debug_instanced_geometry_collision_geometry;
extern bool debug_instanced_geometry_vertex_counts;
extern bool debug_instanced_geometry;
extern bool debug_structure;
extern bool debug_player;
extern bool debug_tangent_space;
extern bool debug_camera;

#endif // __OLD_RENDER_DEBUG_H__
