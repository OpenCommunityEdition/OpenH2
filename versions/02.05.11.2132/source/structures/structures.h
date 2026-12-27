#ifndef __STRUCTURES_H__
#define __STRUCTURES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

union real_point3d;
union real_vector3d;
struct structure_bsp;
struct render_fog;

/* ---------- prototypes */

void structures_initialize(void);
void structures_initialize_for_new_map(void);
void structures_dispose_from_old_map(void);
void structures_dispose(void);
bool sphere_intersects_cluster_portal(structure_bsp *structure, short portal_index, real_point3d const *point, real radius);
short structure_clusters_in_sphere(short cluster_index, real_point3d const *position, real radius, short maximum_count, short *intersected_indices);
short structure_clusters_in_cone(short position_cluster_index, real_point3d const *position, real_vector3d const *direction, real distance, real sine, real cosine, short maximum_cluster_count, short *cluster_indices);
void structure_cluster_marker_begin(void);
bool structure_cluster_unmarked(short cluster_index);
bool structure_cluster_mark(short cluster_index);
void structure_cluster_marker_end(void);
bool structure_render_surface_from_point_and_leaf(real_point3d const *point, long leaf_index, long plane_index, long *out_lightmap_index, long *out_cluster_index, long *out_part_index, long *out_part_strip_index, long *out_lightmap_triangle_index, real *s, real *t);
bool structure_test_vector(real_point3d const *p, real_vector3d const *v, real_point3d *collision_point, bool require_lightmap, long *lightmap_index, long *cluster_index, long *part_index, long *part_strip_index, long *lightmap_triangle_index, real *s, real *t);
bool structure_get_sky(long cluster_index, long *visible_sky_index);
void render_debug_fog_planes(void);
long structure_get_planar_fog_definition_index(structure_bsp const *structure, short cluster_index, bool get_fog_from_sky);
void structure_get_planar_fog(short cluster_index, render_fog *fog);

/* ---------- globals */

extern bool debug_fog_planes;
extern bool debug_structure_sampling;

#endif // __STRUCTURES_H__
