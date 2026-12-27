#ifndef __VISIBILITY_H__
#define __VISIBILITY_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"

/* ---------- constants */

#define VISIBILITY_H "..\\..\\source\\visibility\\visibility.h"

enum
{
	MAXIMUM_PROJECTIONS_PER_VISIBILITY_REGION = 6,
	MAXIMUM_CLUSTERS_PER_VISIBILITY_REGION = 128,
	MAXIMUM_VOLUMES_PER_VISIBILITY_REGION = 512,
	MAXIMUM_INTERSECTIONS_PER_VISIBILITY_REGION = 1024
};

enum
{
	_pyramid_top_left = 0,
	_pyramid_bottom_left,
	_pyramid_top_right,
	_pyramid_bottom_right,
	_pyramid_tip,
	k_vertices_per_pyramid_count
};

enum
{
	_frustum_plane_left = 0,
	_frustum_plane_right,
	_frustum_plane_top,
	_frustum_plane_bottom,
	_frustum_plane_near,
	_frustum_plane_far,
	k_planes_per_frustum_count
};

/* ---------- forward declarations */

union real_argb_color;

/* ---------- types */

struct visibility_volume
{
	long projection_index;
	long region_cluster_index;
	long plane_index;
	long parent_volume_index;
	real_rectangle2d frustum_bounds;
	real portal_nearest_z;
	real_point3d world_vertices[k_vertices_per_pyramid_count];
	real_rectangle3d world_bounds;
	real_plane3d world_planes[k_planes_per_frustum_count];
	real_vector3d world_edge_vectors[4];
};

struct visibility_projection
{
	bool parallel_projection_flag;
	real_matrix4x3 world_to_basis;
	real_matrix4x3 basis_to_world;
	bool near_bounded_flag;
	real near_distance;
	real_plane3d near_plane;
	bool far_bounded_flag;
	bool far_bounded_spherical_flag;
	real far_distance;
	bool volume_bounded_flag;
	visibility_volume volume;
	long convex_hull_point_count;
	real_point2d convex_hull_points[4];
};

struct visibility_cluster
{
	short cluster_index;
	short volume_counts[MAXIMUM_PROJECTIONS_PER_VISIBILITY_REGION];
	short first_volume_indices[MAXIMUM_PROJECTIONS_PER_VISIBILITY_REGION];
	short intersection_counts[MAXIMUM_PROJECTIONS_PER_VISIBILITY_REGION];
	short first_intersection_indices[MAXIMUM_PROJECTIONS_PER_VISIBILITY_REGION];
};

struct visibility_volume_intersection
{
	real_rectangle3d intersection_bounds;
	real_rectangle3d lit_bounds;
	real_point2d project_points_convex_hull[12];
	short projected_points_convex_hull_count;
	long light_volume_index;
	long light_projection_index;
};

/* The arrays belong to whoever has the region built. */
struct visibility_region
{
	short projection_count;
	visibility_projection const *projections[MAXIMUM_PROJECTIONS_PER_VISIBILITY_REGION];
	short cluster_count;
	visibility_cluster *clusters;
	long *cluster_remap_table;
	short volume_count;
	visibility_volume *volumes;
	short intersection_count;
	visibility_volume_intersection *intersections;
};

/* ---------- public code */

inline visibility_cluster const *visibility_region_get_cluster(visibility_region const *region, long region_cluster_index)
{
	match_assert(VISIBILITY_H, 111, region);
	match_assert(VISIBILITY_H, 112, region->clusters);
	match_assert(VISIBILITY_H, 113, (region_cluster_index >= 0) && (region_cluster_index < region->cluster_count));

	return &region->clusters[region_cluster_index];
}

inline visibility_volume const *visibility_region_get_volume(visibility_region const *region, long region_volume_index)
{
	match_assert(VISIBILITY_H, 119, region);
	match_assert(VISIBILITY_H, 120, region->volumes);
	match_assert(VISIBILITY_H, 121, (region_volume_index >= 0) && (region_volume_index < region->volume_count));

	return &region->volumes[region_volume_index];
}

inline visibility_volume const *visibility_region_get_cluster_volume(visibility_region const *region, visibility_cluster const *cluster, long projection_index, long cluster_volume_index)
{
	match_assert(VISIBILITY_H, 127, region);
	match_assert(VISIBILITY_H, 128, (cluster >= &region->clusters[0]) && (cluster < &region->clusters[region->cluster_count]));
	match_assert(VISIBILITY_H, 129, projection_index>=0 && projection_index<region->projection_count);

	return visibility_region_get_volume(region, cluster->first_volume_indices[projection_index] + cluster_volume_index);
}

/* ---------- prototypes */

void visibility_build_region_from_projections(long projection_count, visibility_projection const *projections, long initial_cluster_index, bool ignore_portal_volumes, bool region_is_rendered_camera, visibility_region *region);
void visibility_build_region_from_projection(visibility_projection const *projection, long initial_cluster_index, bool ignore_portal_volumes, bool region_is_rendered_camera, visibility_region *region);
bool visibility_volume_build(visibility_projection const *projection, long projection_index, real_rectangle2d const *frustum_bounds, visibility_volume *volume);
bool visibility_volumes_intersect(visibility_projection const *light_projection, visibility_volume const *light_volume, visibility_projection const *camera_projection, visibility_volume const *camera_volume, visibility_volume_intersection *output_intersection, bool create_convex_hull);
void visibility_build_region_from_pvs(visibility_projection const *projection, long initial_cluster_reference, visibility_region *region);
bool visibility_region_test_sphere(visibility_region const *region, long region_cluster_index, real_point3d const *bounding_center, real bounding_radius);
bool visibility_region_test_box(visibility_region const *region, long region_cluster_index, real_rectangle3d const *bounding_box, bool test_frustum_against_cube);
bool visibility_project_sphere(visibility_projection const *projection, real_point3d const *center, real radius, real_rectangle3d *projected_bounds);
bool visibility_project_box(visibility_projection const *projection, real_rectangle3d const *bound, real_rectangle3d *projected_bounds);
bool visibility_project_connected_points_clipped(visibility_projection const *projection, real k_near_plane_offset, real_point3d const *k_world_volume_points, long k_world_volume_points_count, real_point3d *clipped_projected_point_cloud_out, short *clipped_projected_point_cloud_out_count, long k_max_clipped_points_out, real_rectangle3d *projected_bounds, bool clip_near_plane, bool clip_far_plane, bool clip_output_points_to_projection);
bool visibility_draw_projected_box(visibility_projection const *projection, real_rectangle3d const *projected_bounds, real_argb_color const *color);

/* ---------- globals */

extern bool visibility_perform_final_checks;
extern bool visibility_merge_working_portals;
extern real visibility_merge_fudge_factor;
extern bool visibility_debug_region_projections;
extern bool visibility_debug_working_portals;
extern bool visibility_debug_region_volumes;
extern bool visibility_debug_volume_intersections;
extern bool visibility_debug_region_volumes_by_cluster_index;
extern long visibility_debug_region_volumes_cluster_index;
extern bool visibility_debug_portals;
extern bool visibility_debug_subcluster_lighting;
extern bool visibility_debug_subcluster_cycle;
extern bool visibility_debug_subcluster_lighting_text_list;
extern bool visibility_dont_use_precomputed_lights;
extern bool visibility_disable_traversal_order_sorting;

#endif // __VISIBILITY_H__
