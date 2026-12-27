#ifndef __VISIBILITY_PROJECTIONS_AND_VOLUMES_H__
#define __VISIBILITY_PROJECTIONS_AND_VOLUMES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

union real_argb_color;
union real_point3d;
union real_rectangle2d;
union real_rectangle3d;
struct s_visibility_region;
struct visibility_projection;
struct visibility_volume;
struct visibility_volume_intersection;

/* ---------- prototypes */

bool visibility_volume_build(visibility_projection const *projection, long projection_index, real_rectangle2d const *frustum_bounds, visibility_volume *volume);
bool visibility_volumes_intersect(visibility_projection const *light_projection, visibility_volume const *light_volume, visibility_projection const *camera_projection, visibility_volume const *camera_volume, visibility_volume_intersection *output_intersection, bool create_convex_hull);
bool visibility_region_test_sphere(s_visibility_region const *region, long region_cluster_index, real_point3d const *bounding_center, real bounding_radius, bool *fully_contained);
bool visibility_region_test_box(s_visibility_region const *region, long region_cluster_index, real_rectangle3d const *bounding_box, bool test_frustum_against_cube);
bool visibility_project_sphere(visibility_projection const *projection, real_point3d const *center, real radius, real_rectangle3d *projected_bounds);
bool visibility_project_box(visibility_projection const *projection, real_rectangle3d const *bound, real_rectangle3d *projected_bounds);
bool visibility_project_connected_points_clipped(visibility_projection const *projection, real k_near_plane_offset, real_point3d const *k_world_volume_points, long k_world_volume_points_count, real_point3d *clipped_projected_point_cloud_out, short *clipped_projected_point_cloud_out_count, long k_max_clipped_points_out, real_rectangle3d *projected_bounds, bool clip_near_plane, bool clip_far_plane, bool clip_output_points_to_projection);
bool visibility_draw_projected_box(visibility_projection const *projection, real_rectangle3d const *projected_bounds, real_argb_color const *color);

#endif // __VISIBILITY_PROJECTIONS_AND_VOLUMES_H__
