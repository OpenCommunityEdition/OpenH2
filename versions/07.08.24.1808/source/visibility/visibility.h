#ifndef __VISIBILITY_H__
#define __VISIBILITY_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"

/* ---------- constants */

#define VISIBILITY_H "e:\\h2v\\main\\source\\visibility\\visibility.h"

enum
{
	MAXIMUM_PROJECTIONS_PER_VISIBILITY_REGION = 6,
	MAXIMUM_CLUSTERS_PER_VISIBILITY_REGION = 128,
	MAXIMUM_VOLUMES_PER_VISIBILITY_REGION = 512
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

struct s_visibility_region
{
	short projection_count;
	visibility_projection projections[MAXIMUM_PROJECTIONS_PER_VISIBILITY_REGION];
	short cluster_count;
	visibility_cluster clusters[MAXIMUM_CLUSTERS_PER_VISIBILITY_REGION];
	long cluster_remap_table[MAXIMUM_CLUSTERS_PER_VISIBILITY_REGION];
	short volume_count;
	visibility_volume volumes[MAXIMUM_VOLUMES_PER_VISIBILITY_REGION];
};

/* ---------- public code */

inline visibility_cluster const *visibility_region_get_cluster(s_visibility_region const *region, long region_cluster_index)
{
	match_assert(VISIBILITY_H, 105, region);
	match_assert(VISIBILITY_H, 106, region->clusters);
	match_assert(VISIBILITY_H, 107, (region_cluster_index >= 0) && (region_cluster_index < region->cluster_count));

	return &region->clusters[region_cluster_index];
}

inline visibility_volume const *visibility_region_get_volume(s_visibility_region const *region, long region_volume_index)
{
	match_assert(VISIBILITY_H, 113, region);
	match_assert(VISIBILITY_H, 114, region->volumes);
	match_assert(VISIBILITY_H, 115, (region_volume_index >= 0) && (region_volume_index < region->volume_count));

	return &region->volumes[region_volume_index];
}

inline visibility_volume const *visibility_region_get_cluster_volume(s_visibility_region const *region, visibility_cluster const *cluster, long projection_index, long cluster_volume_index)
{
	match_assert(VISIBILITY_H, 121, region);
	match_assert(VISIBILITY_H, 122, (cluster >= &region->clusters[0]) && (cluster < &region->clusters[region->cluster_count]));
	match_assert(VISIBILITY_H, 123, projection_index>=0 && projection_index<region->projection_count);
#ifdef TAG_BUILD
	match_assert(VISIBILITY_H, 125, projection_index <= MAXIMUM_PROJECTIONS_PER_VISIBILITY_REGION);
#endif

	return visibility_region_get_volume(region, cluster->first_volume_indices[projection_index] + cluster_volume_index);
}

#endif // __VISIBILITY_H__
