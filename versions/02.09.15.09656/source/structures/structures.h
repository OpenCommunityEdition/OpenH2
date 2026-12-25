#ifndef __STRUCTURES_H__
#define __STRUCTURES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- types */

/* The triangle a collision hit, for sampling its lightmap: of a cluster, an instance or an object, whose index is set.
   s and t are the position in the triangle. */
struct geometry_lightmap_lookup
{
	long cluster_index;
	long instance_index;
	long object_index;
	long render_model_index;
	long collision_model_index;
	long section_index;
	long lightmap_group_index;
	long region_index;
	long part_index;
	long strip_index;
	long triangle_index;
	long node_index;
	real s;
	real t;
};

/* ---------- forward declarations */

struct cluster_portal;
struct collision_result;
union real_point3d;
union real_rgb_color;
union real_vector3d;
struct structure_bsp;

/* ---------- prototypes */

void structures_initialize(void);
void structures_initialize_for_new_map(void);
void structures_dispose_from_old_map(void);
void structures_dispose(void);
bool sphere_intersects_cluster_portal(structure_bsp *structure, short portal_index, real_point3d const *point, real radius);
short structure_clusters_in_bitvector(unsigned long const *cluster_bitvector, short maximum_count, short *intersected_indices, short *out_actual_cluster_count);
short structure_clusters_in_sphere(short cluster_index, real_point3d const *position, real radius, short maximum_count, short *intersected_indices, short *out_actual_cluster_count);
short structure_clusters_in_cone(short position_cluster_index, real_point3d const *position, real_vector3d const *direction, real distance, real sine, real cosine, short maximum_cluster_count, short *cluster_indices, short *out_actual_cluster_count);
void structure_cluster_marker_begin(void);
bool structure_cluster_unmarked(short cluster_index);
bool structure_cluster_mark(short cluster_index);
void structure_cluster_marker_end(void);
void structure_instanced_geometry_marker_begin(void);
bool structure_instanced_geometry_unmarked(short instanced_geometry_index);
bool structure_instanced_geometry_mark(short instanced_geometry_index);
void structure_instanced_geometry_marker_end(void);
bool structure_render_surface_from_point_and_leaf(collision_result const *collision, geometry_lightmap_lookup *geometry, bool blocking);
bool structure_test_vector(real_point3d const *p, real_vector3d const *v, real_point3d *collision_point, long ignore_object_index, bool blocking, bool ignore_non_prt_objects, geometry_lightmap_lookup *geometry);
bool structure_get_geometry(collision_result const *collision, geometry_lightmap_lookup *geometry);
real structure_distance_to_portal(structure_bsp const *structure, cluster_portal const *portal, real_point3d const *point);
bool structure_get_sky(long cluster_index, long *visible_sky_index, real_rgb_color *clear_color, bool *clear_color_active);
void structure_cluster_get_bounding_sphere(long cluster_index, real_point3d *center, real *radius);
void render_debug_fog_planes(void);

/* ---------- globals */

extern bool debug_fog_planes;
extern bool debug_structure_sampling;

#endif // __STRUCTURES_H__
