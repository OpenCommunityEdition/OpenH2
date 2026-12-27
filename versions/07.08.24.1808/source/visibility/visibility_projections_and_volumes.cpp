/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "math/convex_hulls.h"
#include "math/geometry.h"
#include "math/real_math.h"
#include "physics/collision_bsp_definitions.h"
#include "render/render_debug.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_groups.h"
#include "visibility/visibility.h"
#include "visibility/visibility_projections_and_volumes.h"
#include "visibility/visibility_test.h"

/* ---------- constants */

#define THIS_FILE "..\\visibility\\visibility_projections_and_volumes.cpp"

/* A point has to be at least this far in front of the origin to be projected. */
#define MINIMUM_PROJECTION_DISTANCE 0.0000152588f

enum
{
	k_vertices_per_cube_count = 8,
	k_edges_per_cube_count = 12
};

/* ---------- macros */

#define SQUARE(x) ((x) * (x))

#define vertex_on_plane(plane, vertex) \
	_realcmp(plane3d_distance_to_point(plane, vertex), 0.0f, 0.01f)

/* ---------- globals */

static profile_section visibility_project_connected_points_clipped_section = { "visibility_project_connected_points_clipped", NONE, true };

/* ---------- public code */

bool visibility_volume_build(visibility_projection const *projection, long projection_index, real_rectangle2d const *frustum_bounds, visibility_volume *volume)
{
	bool success = false;

	match_assert(THIS_FILE, 59, projection);
	match_assert(THIS_FILE, 60, frustum_bounds);
	match_assert(THIS_FILE, 61, volume);

	if (frustum_bounds->x0 < frustum_bounds->x1 && frustum_bounds->y0 < frustum_bounds->y1)
	{
		static bool warn = true;
		real_rectangle2d far_bounds;

		volume->frustum_bounds = *frustum_bounds;
		volume->projection_index = projection_index;

		match_assert(THIS_FILE, 67, volume->frustum_bounds.x0<volume->frustum_bounds.x1);
		match_assert(THIS_FILE, 68, volume->frustum_bounds.y0<volume->frustum_bounds.y1);

		match_assert(THIS_FILE, 70, projection->far_bounded_flag);
		match_assert_valid_real_vector3d_right_handed_axes3(THIS_FILE, 73, &projection->basis_to_world.basis[_x], &projection->basis_to_world.basis[_y], &projection->basis_to_world.basis[_z]);
		match_assert_valid_real_point3d(THIS_FILE, 74, &projection->basis_to_world.position);
		match_assert(THIS_FILE, 75, projection->basis_to_world.scale == 1.0f);

		real_rectangle2d_scale_about_origin(&volume->frustum_bounds, projection->far_distance, &far_bounds);
		set_real_point3d(&volume->world_vertices[_pyramid_bottom_left], far_bounds.x0, far_bounds.y0, -projection->far_distance);
		set_real_point3d(&volume->world_vertices[_pyramid_bottom_right], far_bounds.x1, far_bounds.y0, -projection->far_distance);
		set_real_point3d(&volume->world_vertices[_pyramid_top_left], far_bounds.x0, far_bounds.y1, -projection->far_distance);
		set_real_point3d(&volume->world_vertices[_pyramid_top_right], far_bounds.x1, far_bounds.y1, -projection->far_distance);

		matrix4x3_transform_points(&projection->basis_to_world, k_vertices_per_quadrilateral_count, volume->world_vertices, volume->world_vertices);
		volume->world_vertices[_pyramid_tip] = projection->basis_to_world.position;

		volume->world_bounds = *global_null_rectangle3d;
		real_rectangle3d_enclose_points(&volume->world_bounds, NUMBEROF(volume->world_vertices), volume->world_vertices);

		set_real_vector3d(&volume->world_planes[_frustum_plane_left].n, -1.0f, 0.0f, -volume->frustum_bounds.x0);
		normalize3d(&volume->world_planes[_frustum_plane_left].n);
		volume->world_planes[_frustum_plane_left].d = 0.0f;
		matrix4x3_transform_plane(&projection->basis_to_world, &volume->world_planes[_frustum_plane_left], &volume->world_planes[_frustum_plane_left]);

		set_real_vector3d(&volume->world_planes[_frustum_plane_right].n, 1.0f, 0.0f, volume->frustum_bounds.x1);
		normalize3d(&volume->world_planes[_frustum_plane_right].n);
		volume->world_planes[_frustum_plane_right].d = 0.0f;
		matrix4x3_transform_plane(&projection->basis_to_world, &volume->world_planes[_frustum_plane_right], &volume->world_planes[_frustum_plane_right]);

		set_real_vector3d(&volume->world_planes[_frustum_plane_top].n, 0.0f, -1.0f, -volume->frustum_bounds.y0);
		normalize3d(&volume->world_planes[_frustum_plane_top].n);
		volume->world_planes[_frustum_plane_top].d = 0.0f;
		matrix4x3_transform_plane(&projection->basis_to_world, &volume->world_planes[_frustum_plane_top], &volume->world_planes[_frustum_plane_top]);

		set_real_vector3d(&volume->world_planes[_frustum_plane_bottom].n, 0.0f, 1.0f, volume->frustum_bounds.y1);
		normalize3d(&volume->world_planes[_frustum_plane_bottom].n);
		volume->world_planes[_frustum_plane_bottom].d = 0.0f;
		matrix4x3_transform_plane(&projection->basis_to_world, &volume->world_planes[_frustum_plane_bottom], &volume->world_planes[_frustum_plane_bottom]);

		if (projection->near_bounded_flag)
		{
			plane3d_negate(&projection->near_plane, &volume->world_planes[_frustum_plane_near]);
		}
		else
		{
			set_real_vector3d(&volume->world_planes[_frustum_plane_near].n, 0.0f, 0.0f, 1.0f);
			volume->world_planes[_frustum_plane_near].d = 0.0f;
			matrix4x3_transform_plane(&projection->basis_to_world, &volume->world_planes[_frustum_plane_near], &volume->world_planes[_frustum_plane_near]);
		}

		set_real_vector3d(&volume->world_planes[_frustum_plane_far].n, 0.0f, 0.0f, -1.0f);
		volume->world_planes[_frustum_plane_far].d = projection->far_distance;
		matrix4x3_transform_plane(&projection->basis_to_world, &volume->world_planes[_frustum_plane_far], &volume->world_planes[_frustum_plane_far]);

		vector_from_points3d(&volume->world_vertices[_pyramid_tip], &volume->world_vertices[_pyramid_top_left], &volume->world_edge_vectors[_pyramid_top_left]);
		vector_from_points3d(&volume->world_vertices[_pyramid_tip], &volume->world_vertices[_pyramid_bottom_left], &volume->world_edge_vectors[_pyramid_bottom_left]);
		vector_from_points3d(&volume->world_vertices[_pyramid_tip], &volume->world_vertices[_pyramid_top_right], &volume->world_edge_vectors[_pyramid_top_right]);
		vector_from_points3d(&volume->world_vertices[_pyramid_tip], &volume->world_vertices[_pyramid_bottom_right], &volume->world_edge_vectors[_pyramid_bottom_right]);

		char const *error_reason = NULL;
		if (!vertex_on_plane(&volume->world_planes[_frustum_plane_left], &volume->world_vertices[_pyramid_bottom_left])
			|| !vertex_on_plane(&volume->world_planes[_frustum_plane_top], &volume->world_vertices[_pyramid_bottom_left])
			|| !vertex_on_plane(&volume->world_planes[_frustum_plane_far], &volume->world_vertices[_pyramid_bottom_left]))
		{
			error_reason = "_pyramid_bottom_left world-vertex off planes";
		}
		if (!vertex_on_plane(&volume->world_planes[_frustum_plane_right], &volume->world_vertices[_pyramid_bottom_right])
			|| !vertex_on_plane(&volume->world_planes[_frustum_plane_top], &volume->world_vertices[_pyramid_bottom_right])
			|| !vertex_on_plane(&volume->world_planes[_frustum_plane_far], &volume->world_vertices[_pyramid_bottom_right]))
		{
			error_reason = "_pyramid_bottom_right world-vertex off planes";
		}
		if (!vertex_on_plane(&volume->world_planes[_frustum_plane_left], &volume->world_vertices[_pyramid_top_left])
			|| !vertex_on_plane(&volume->world_planes[_frustum_plane_bottom], &volume->world_vertices[_pyramid_top_left])
			|| !vertex_on_plane(&volume->world_planes[_frustum_plane_far], &volume->world_vertices[_pyramid_top_left]))
		{
			error_reason = "_pyramid_top_left world-vertex off planes";
		}
		if (!vertex_on_plane(&volume->world_planes[_frustum_plane_right], &volume->world_vertices[_pyramid_top_right])
			|| !vertex_on_plane(&volume->world_planes[_frustum_plane_bottom], &volume->world_vertices[_pyramid_top_right])
			|| !vertex_on_plane(&volume->world_planes[_frustum_plane_far], &volume->world_vertices[_pyramid_top_right]))
		{
			error_reason = "_pyramid_top_right world-vertex off planes";
		}
		if (!vertex_on_plane(&volume->world_planes[_frustum_plane_left], &volume->world_vertices[_pyramid_tip])
			|| !vertex_on_plane(&volume->world_planes[_frustum_plane_right], &volume->world_vertices[_pyramid_tip])
			|| !vertex_on_plane(&volume->world_planes[_frustum_plane_top], &volume->world_vertices[_pyramid_tip])
			|| !vertex_on_plane(&volume->world_planes[_frustum_plane_bottom], &volume->world_vertices[_pyramid_tip]))
		{
			error_reason = "_pyramid_tip world-vertex off planes";
		}

		if (warn && error_reason)
		{
#ifdef DEBUG
			error(_error_silent, csnzprintf(temporary, sizeof(temporary), "visibility_volume_build: geometry error (%s)", error_reason));
#endif
			warn = false;
		}

		success = true;
	}

	return success;
}

bool visibility_volumes_intersect(visibility_projection const *light_projection, visibility_volume const *light_volume, visibility_projection const *camera_projection, visibility_volume const *camera_volume, visibility_volume_intersection *output_intersection, bool create_convex_hull)
{
	bool volumes_intersect = false;
	long point_count;
	real_point3d points[k_vertices_per_cube_count];
	long edge_count;
	long const k_pyramid_edge_table[8][2] =
	{
		{ _pyramid_top_left, _pyramid_bottom_left }, { _pyramid_bottom_left, _pyramid_bottom_right },
		{ _pyramid_bottom_right, _pyramid_top_right }, { _pyramid_top_right, _pyramid_top_left },
		{ _pyramid_tip, _pyramid_top_left }, { _pyramid_tip, _pyramid_bottom_left },
		{ _pyramid_tip, _pyramid_top_right }, { _pyramid_tip, _pyramid_bottom_right }
	};
	long const k_frustum_edge_table[k_edges_per_cube_count][2] =
	{
		{ 0, 1 }, { 1, 3 }, { 3, 2 }, { 2, 0 },
		{ 4, 5 }, { 5, 7 }, { 7, 6 }, { 6, 4 },
		{ 4, 0 }, { 5, 1 }, { 6, 2 }, { 7, 3 }
	};
	long const (*edge_table)[2];

	if (camera_volume->plane_index != NONE)
	{
		structure_bsp const *structure = global_structure_bsp_get();
		real_plane3d const *plane = TAG_BLOCK_GET_ELEMENT(&TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 252, structure)->collision_bsp, 0, collision_bsp)->bsp3d.planes, camera_volume->plane_index, real_plane3d);
		long point_index;

		for (point_index = 0; point_index < k_vertices_per_quadrilateral_count; point_index++)
		{
			match_assert(THIS_FILE, 259, plane);
			real intersection_distance = vector_intersect_plane3d(&camera_volume->world_vertices[_pyramid_tip], &camera_volume->world_edge_vectors[point_index], plane);

			points[point_index] = camera_volume->world_vertices[point_index];
			point_from_line3d(&camera_volume->world_vertices[_pyramid_tip], &camera_volume->world_edge_vectors[point_index], intersection_distance, &points[point_index + k_vertices_per_quadrilateral_count]);
		}

		point_count = NUMBEROF(points);
		edge_count = NUMBEROF(k_frustum_edge_table);
		edge_table = k_frustum_edge_table;
	}
	else
	{
		csmemcpy(points, camera_volume->world_vertices, sizeof(camera_volume->world_vertices));
		point_count = NUMBEROF(camera_volume->world_vertices);
		edge_count = NUMBEROF(k_pyramid_edge_table);
		edge_table = k_pyramid_edge_table;
	}

	{
		long const MAXIMUM_CLIPPED_POINTS = 24;
		long edge_index;
		long input_edge_points_count = 0;
		real_point3d input_edge_points[MAXIMUM_CLIPPED_POINTS];
		real_point3d output_projected_clipped_points[MAXIMUM_CLIPPED_POINTS];
		short output_projected_clipped_point_count;
		real near_plane_offset = MAX(MINIMUM_PROJECTION_DISTANCE, light_volume->portal_nearest_z);
		real_rectangle3d projected_volume_bounds;

		projected_volume_bounds = *global_null_rectangle3d;

		match_assert(THIS_FILE, 294, edge_count <= k_edges_per_cube_count);
		for (edge_index = 0; edge_index < edge_count; edge_index++)
		{
			long const *edge = edge_table[edge_index];

			match_assert(THIS_FILE, 300, input_edge_points_count <= MAXIMUM_CLIPPED_POINTS-2);
			input_edge_points[input_edge_points_count] = points[edge[0]];
			input_edge_points_count++;
			input_edge_points[input_edge_points_count] = points[edge[1]];
			input_edge_points_count++;
		}

		visibility_project_connected_points_clipped(
			light_projection,
			near_plane_offset,
			input_edge_points,
			input_edge_points_count,
			output_projected_clipped_points,
			&output_projected_clipped_point_count,
			MAXIMUM_CLIPPED_POINTS,
			&projected_volume_bounds,
			true,
			true,
			false);

		output_intersection->intersection_bounds = *global_null_rectangle3d;
		output_intersection->lit_bounds = *global_null_rectangle3d;
		output_intersection->projected_points_convex_hull_count = 0;

		if (output_projected_clipped_point_count >= 4
			&& real_rectangle2d_compute_intersection((real_rectangle2d const *)&projected_volume_bounds, &light_volume->frustum_bounds, (real_rectangle2d *)&output_intersection->intersection_bounds))
		{
			volumes_intersect = true;

			match_assert(THIS_FILE, 319, projected_volume_bounds.z0 <= projected_volume_bounds.z1);
			if (create_convex_hull)
			{
				output_intersection->projected_points_convex_hull_count = convex_hull2d_create_from_points3d(
					output_projected_clipped_point_count,
					output_projected_clipped_points,
					output_intersection->project_points_convex_hull);
			}

			output_intersection->intersection_bounds.z0 = projected_volume_bounds.z0;
			output_intersection->intersection_bounds.z1 = projected_volume_bounds.z1;
		}
	}

	return volumes_intersect;
}

bool visibility_region_test_sphere(s_visibility_region const *region, long region_cluster_index, real_point3d const *bounding_center, real bounding_radius, bool *fully_contained)
{
	visibility_cluster const *cluster = visibility_region_get_cluster(region, region_cluster_index);
	long projection_index;
	long cluster_volume_index;
	bool intersection = false;

	*fully_contained = false;

	for (projection_index = 0; projection_index < region->projection_count; projection_index++)
	{
		for (cluster_volume_index = 0; cluster_volume_index < cluster->volume_counts[projection_index] && !*fully_contained; cluster_volume_index++)
		{
			visibility_volume const *volume = visibility_region_get_cluster_volume(region, cluster, projection_index, cluster_volume_index);
			long intersection_test = visibility_volume_test_sphere(volume, bounding_center, bounding_radius);

			if (intersection_test != _visibility_none)
			{
				intersection = true;
				if (!*fully_contained)
				{
					*fully_contained = intersection_test == _visibility_complete;
				}
			}
		}
	}

	return intersection;
}

bool visibility_region_test_box(s_visibility_region const *region, long region_cluster_index, real_rectangle3d const *bounding_box, bool test_frustum_against_cube)
{
	visibility_cluster const *cluster = visibility_region_get_cluster(region, region_cluster_index);
	long cluster_volume_index;
	long projection_index;
	bool intersection = false;

	for (projection_index = 0; projection_index < region->projection_count; projection_index++)
	{
		for (cluster_volume_index = 0; cluster_volume_index < cluster->volume_counts[projection_index]; cluster_volume_index++)
		{
			visibility_volume const *volume = visibility_region_get_cluster_volume(region, cluster, projection_index, cluster_volume_index);

			if (visibility_volume_test_box(volume, bounding_box, test_frustum_against_cube) != _visibility_none)
			{
				intersection = true;
				break;
			}
		}
	}

	return intersection;
}

bool visibility_project_sphere(visibility_projection const *projection, real_point3d const *center, real radius, real_rectangle3d *projected_bounds)
{
	real_point3d basis_space_center;
	bool projection_valid = true;
	real const k_max_bounds = 10000.0f;

	match_assert(THIS_FILE, 415, projection);
	match_assert(THIS_FILE, 416, center);
	match_assert(THIS_FILE, 417, projected_bounds);

	matrix4x3_transform_point(&projection->world_to_basis, center, &basis_space_center);

	if (basis_space_center.z > radius)
	{
		projection_valid = false;
	}
	else
	{
		real_rectangle3d sphere_bound;
		long dimension_index;

		for (dimension_index = 0; dimension_index < 2; dimension_index++)
		{
			real dist_2d = sqrt(SQUARE(basis_space_center.n[dimension_index]) + SQUARE(basis_space_center.z));

			if (dist_2d <= radius)
			{
				sphere_bound.m[dimension_index][0] = -k_max_bounds;
				sphere_bound.m[dimension_index][1] = k_max_bounds;
			}
			else
			{
				real alpha = asin(radius / dist_2d);
				real theta = atan2(basis_space_center.n[dimension_index], -basis_space_center.z);

				if (theta - alpha < -_pi / 2.0f)
				{
					sphere_bound.m[dimension_index][0] = -k_max_bounds;
				}
				else
				{
					sphere_bound.m[dimension_index][0] = tan(theta - alpha);
				}

				if (theta + alpha > _pi / 2.0f)
				{
					sphere_bound.m[dimension_index][1] = k_max_bounds;
				}
				else
				{
					sphere_bound.m[dimension_index][1] = tan(theta + alpha);
				}
			}
		}

		sphere_bound.z0 = MIN(basis_space_center.z - radius, -MINIMUM_PROJECTION_DISTANCE);
		sphere_bound.z1 = MIN(basis_space_center.z + radius, -MINIMUM_PROJECTION_DISTANCE);

		*projected_bounds = sphere_bound;
	}

	return projection_valid;
}

bool visibility_project_box(visibility_projection const *projection, real_rectangle3d const *bound, real_rectangle3d *projected_bounds)
{
	real_point3d worldspace_points[k_vertices_per_cube_count];
	long corner_index;
	bool all_behind = true;

	match_assert(THIS_FILE, 489, projection);
	match_assert(THIS_FILE, 490, bound);
	match_assert(THIS_FILE, 491, projected_bounds);

	*projected_bounds = *global_null_rectangle3d;
	rectangle3d_build_vertices(bound, k_vertices_per_cube_count, worldspace_points);

	for (corner_index = 0; corner_index < k_vertices_per_cube_count; corner_index++)
	{
		real_point3d transformed_point;
		real_point3d projected_point;
		real safe_z;

		matrix4x3_transform_point(&projection->world_to_basis, &worldspace_points[corner_index], &transformed_point);

		if (transformed_point.z < -MINIMUM_PROJECTION_DISTANCE)
		{
			all_behind = false;
		}

		safe_z = MIN(-MINIMUM_PROJECTION_DISTANCE, transformed_point.z);
		projected_point.x = -transformed_point.x / safe_z;
		projected_point.y = -transformed_point.y / safe_z;
		projected_point.z = transformed_point.z;

		real_rectangle3d_enclose_point(projected_bounds, &projected_point);
	}

	return !all_behind;
}

bool visibility_project_connected_points_clipped(visibility_projection const *projection, real k_near_plane_offset, real_point3d const *k_world_volume_points, long k_world_volume_points_count, real_point3d *clipped_projected_point_cloud_out, short *clipped_projected_point_cloud_out_count, long k_max_clipped_points_out, real_rectangle3d *projected_bounds, bool clip_near_plane, bool clip_far_plane, bool clip_output_points_to_projection)
{
	long const k_max_point_cloud_count = 32;
	long const k_max_edge_count = k_max_point_cloud_count / 2;
	real_point3d working_world_point_cloud[k_max_point_cloud_count];
	bool all_behind = true;
	real_plane3d projection_near_plane;
	real_plane3d projection_far_plane;
	bool edge_fully_outside_volume[k_max_edge_count];

	match_assert(THIS_FILE, 542, projection);
	match_assert(THIS_FILE, 543, projected_bounds);
	match_assert(THIS_FILE, 544, k_world_volume_points);
	match_assert(THIS_FILE, 545, k_world_volume_points_count<k_max_point_cloud_count);
	match_assert(THIS_FILE, 546, k_max_clipped_points_out<=k_max_point_cloud_count);

	profile_enter(visibility_project_connected_points_clipped_section);

	clip_far_plane &= projection->far_bounded_flag || projection->far_bounded_spherical_flag;

	*projected_bounds = *global_null_rectangle3d;
	csmemset(edge_fully_outside_volume, 0, sizeof(edge_fully_outside_volume));

	{
		real near_plane_offset = MAX(MINIMUM_PROJECTION_DISTANCE, projection->volume.portal_nearest_z + k_near_plane_offset);
		real_vector3d far_plane_normal;

		plane3d_from_point_and_normal(&projection_near_plane, &projection->volume.world_vertices[_pyramid_tip], &projection->basis_to_world.up);
		plane3d_negate(&projection_near_plane, &projection_near_plane);
		projection_near_plane.d += near_plane_offset;

		negate_vector3d(&projection->basis_to_world.up, &far_plane_normal);
		plane3d_from_point_and_normal(&projection_far_plane, &projection->volume.world_vertices[_pyramid_top_left], &far_plane_normal);
		plane3d_negate(&projection_far_plane, &projection_far_plane);
	}

	csmemcpy(working_world_point_cloud, k_world_volume_points, k_world_volume_points_count * sizeof(real_point3d));

	{
		long plane_index;
		long const k_number_of_volume_clip_planes = 2;

		for (plane_index = 0; plane_index < k_number_of_volume_clip_planes; plane_index++)
		{
			bool point_facing[k_max_point_cloud_count];
			real_plane3d const *intersection_plane;

			if (plane_index == 0 && !clip_near_plane)
			{
				continue;
			}
			if (plane_index == 1 && !clip_far_plane)
			{
				continue;
			}

			if (plane_index == 0)
			{
				intersection_plane = &projection_near_plane;
			}
			else
			{
				intersection_plane = &projection_far_plane;
			}

			for (long point_index = 0; point_index < k_world_volume_points_count; point_index++)
			{
				point_facing[point_index] = plane3d_distance_to_point(intersection_plane, &working_world_point_cloud[point_index]) > -_real_epsilon;
			}

			for (long edge_index = 0; edge_index < k_world_volume_points_count / 2; edge_index++)
			{
				long point_index = edge_index * 2;
				long index_zero = point_index;
				long index_one = point_index + 1;

				match_assert(THIS_FILE, 629, index_one<k_world_volume_points_count);

				edge_fully_outside_volume[edge_index] |= !point_facing[index_zero] && !point_facing[index_one];
				if (!edge_fully_outside_volume[edge_index] && point_facing[index_zero] != point_facing[index_one])
				{
					real_vector3d edge_vector;
					real intersection_distance;
					real_point3d newly_clipped_point;

					vector_from_points3d(&working_world_point_cloud[index_zero], &working_world_point_cloud[index_one], &edge_vector);
					intersection_distance = vector_intersect_plane3d(&working_world_point_cloud[index_zero], &edge_vector, intersection_plane);
					point_from_line3d(&working_world_point_cloud[index_zero], &edge_vector, intersection_distance, &newly_clipped_point);

					if (!point_facing[index_zero])
					{
						working_world_point_cloud[index_zero] = newly_clipped_point;
					}
					else
					{
						working_world_point_cloud[index_one] = newly_clipped_point;
					}
				}
			}
		}
	}

	{
		long edge_index;
		long clipped_point_count = 0;

		for (edge_index = 0; edge_index < k_world_volume_points_count / 2; edge_index++)
		{
			if (!edge_fully_outside_volume[edge_index])
			{
				for (long point_index = 0; point_index < 2; point_index++)
				{
					long world_point_index = edge_index * 2 + point_index;
					real_point3d basis_space_clip_point;
					real_point3d projected_point;
					real oo_safe_z;

					match_assert(THIS_FILE, 682, clipped_point_count<k_max_point_cloud_count);
					matrix4x3_transform_point(&projection->world_to_basis, &working_world_point_cloud[world_point_index], &basis_space_clip_point);

					oo_safe_z = -1.0f / MIN(basis_space_clip_point.z, -MINIMUM_PROJECTION_DISTANCE);
					projected_point.x = basis_space_clip_point.x * oo_safe_z;
					projected_point.y = basis_space_clip_point.y * oo_safe_z;
					projected_point.z = basis_space_clip_point.z;

					if (clipped_projected_point_cloud_out)
					{
						match_assert(THIS_FILE, 694, clipped_point_count<k_max_clipped_points_out);
						clipped_projected_point_cloud_out[clipped_point_count] = projected_point;
					}

					all_behind = false;
					real_rectangle3d_enclose_point(projected_bounds, &projected_point);
					clipped_point_count++;
				}
			}
		}

		if (clipped_projected_point_cloud_out_count)
		{
			*clipped_projected_point_cloud_out_count = (short)clipped_point_count;
		}
	}

	profile_exit(visibility_project_connected_points_clipped_section);

	return !all_behind;
}

bool visibility_draw_projected_box(visibility_projection const *projection, real_rectangle3d const *projected_bounds, real_argb_color const *color)
{
	real_point3d projected_points[k_vertices_per_cube_count];
	real_point3d worldspace_points[k_vertices_per_cube_count];
	long corner_index;
	long slice_index;
	long const slice_count = 10;

	rectangle3d_build_vertices(projected_bounds, k_vertices_per_cube_count, projected_points);

	for (corner_index = 0; corner_index < k_vertices_per_cube_count; corner_index++)
	{
		real_point3d unprojected_point;
		real safe_z = PIN(projected_points[corner_index].z, -65536.0f, 65536.0f);

		unprojected_point.x = -projected_points[corner_index].x * safe_z;
		unprojected_point.y = -projected_points[corner_index].y * safe_z;
		unprojected_point.z = safe_z;
		matrix4x3_inverse_transform_point(&projection->world_to_basis, &unprojected_point, &worldspace_points[corner_index]);
	}

	for (slice_index = 0; slice_index < slice_count; slice_index++)
	{
		real t = (real)slice_index / (slice_count - 1);
		real_point3d corners[k_vertices_per_quadrilateral_count];

		for (corner_index = 0; corner_index < k_vertices_per_quadrilateral_count; corner_index++)
		{
			real_vector3d vec;

			vector_from_points3d(&worldspace_points[corner_index], &worldspace_points[corner_index + k_vertices_per_quadrilateral_count], &vec);
			point_from_line3d(&worldspace_points[corner_index], &vec, t, &corners[corner_index]);
		}

		render_debug_line(true, &corners[0], &corners[1], color);
		render_debug_line(true, &corners[1], &corners[3], color);
		render_debug_line(true, &corners[3], &corners[2], color);
		render_debug_line(true, &corners[2], &corners[0], color);
	}

	return true;
}
