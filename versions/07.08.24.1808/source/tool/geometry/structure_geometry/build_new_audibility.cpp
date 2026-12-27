/* ---------- headers */

#include "architect/h2alang/h2alang.h"
#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/progress.h"
#include "main/console.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "structures/structure_audibility.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"
#include "tag_files/tag_group_tags.h"
#include "tool/geometry/structure_geometry/build_new_audibility.h"

#include <algorithm>
#include <boost/scoped_ptr.hpp>
#include <map>
#include <math.h>
#include <set>
#include <utility>

/* ---------- constants */

#define THIS_FILE ".\\geometry\\structure_geometry\\build_new_audibility.cpp"

#define MAXIMUM_PORTAL_PATH_DISTANCE 512.0f

/* the distances that count for the bounds of the encoding and for its error */
#define MINIMUM_ENCODED_CLUSTER_DISTANCE 0.001f

static real const k_maximum_encoded_cluster_distance = 256.0f;
static real const k_maximum_door_distance = 20.0f;

/* ---------- structures */

typedef c_static_stack<long, MAXIMUM_CLUSTER_PORTALS_PER_STRUCTURE> c_portal_path;
typedef c_static_flags<MAXIMUM_CLUSTERS_PER_STRUCTURE> c_cluster_flags;
typedef c_static_flags<MAXIMUM_CLUSTER_PORTALS_PER_STRUCTURE> c_portal_flags;

typedef std::pair<long, long> index_pair;
typedef std::map<index_pair, real> index_pair_distances;
typedef std::set<index_pair> index_pair_set;

struct s_path_portal
{
	real_plane3d plane;
	real_point3d centroid;
	real bounding_radius;
	real_point2d projected_centroid;
	short projection;
	bool projection_sign;
	long vertex_count;
	c_static_array<real_point2d, MAXIMUM_VERTICES_PER_CLUSTER_PORTAL> projected_vertices;
	c_static_array<real_point3d, MAXIMUM_VERTICES_PER_CLUSTER_PORTAL> vertices;
};

/* Pulls a path through the centers of portals tight. */
class c_portal_path_shortener
{
public:
	void build(structure_bsp *structure, c_portal_path const *path);
	real get_length() const;

private:
	void move_point(long point_index);
	void set_point(real_point3d const *point, long point_index);

	long m_point_count;
	c_static_array<real_point3d, MAXIMUM_CLUSTER_PORTALS_PER_STRUCTURE> m_points;
	c_static_array<s_path_portal, MAXIMUM_CLUSTER_PORTALS_PER_STRUCTURE> m_portals;
};

/* The shortest paths from one portal to all others. */
class c_portal_path_finder
{
public:
	c_portal_path_finder() :
		m_valid(false)
	{
	}

	void find_paths(structure_bsp *structure, long starting_portal_index, long first_portal_index);
	void get_cluster_sets(structure_bsp *structure, c_cluster_flags *out_front_cluster_set, c_cluster_flags *out_back_cluster_set);

	real get_distance(long portal_index)
	{
		return m_shortest_portal_distances[portal_index];
	}

	bool is_deafened(long portal_index) const
	{
		return m_deafened_portals.test(portal_index);
	}

private:
	void traverse(structure_bsp *structure, long portal_index, real distance, bool deafened);
	real get_portal_to_portal_distance(structure_bsp *structure, long portal0_index, long portal1_index);
	real compute_portal_to_portal_distance(structure_bsp *structure, long portal0_index, long portal1_index);

	c_portal_flags m_deafened_portals;
	c_portal_flags m_visited_portals;
	c_portal_path m_portal_path;
	long m_starting_portal_index;
	long m_starting_cluster_index_index;
	c_portal_path_shortener m_path_shortener;
	c_static_array<c_portal_path, MAXIMUM_CLUSTER_PORTALS_PER_STRUCTURE> m_shortest_portal_paths;
	c_static_array<real, MAXIMUM_CLUSTER_PORTALS_PER_STRUCTURE> m_shortest_portal_distances;
	c_static_array<long, MAXIMUM_CLUSTER_PORTALS_PER_STRUCTURE> m_path_starting_cluster_index_indices;
	c_static_flags<MAXIMUM_CLUSTER_PORTALS_PER_STRUCTURE * MAXIMUM_CLUSTER_PORTALS_PER_STRUCTURE> m_valid_portal_to_portal_distances;
	c_static_array<real, MAXIMUM_CLUSTER_PORTALS_PER_STRUCTURE * MAXIMUM_CLUSTER_PORTALS_PER_STRUCTURE> m_portal_to_portal_distances;
	bool m_valid;
};

/* ---------- code */

inline real_point2d *project_point_onto_plane2d(real_point2d const *point, real_plane2d const *plane, real_point2d *result)
{
	real t = vector_intersect_plane2d(point, &plane->n, plane);

	return point_from_line2d(point, &plane->n, t, result);
}

inline real_point3d *project_point_onto_plane3d(real_point3d const *point, real_plane3d const *plane, real_point3d *result)
{
	real t = vector_intersect_plane3d(point, &plane->n, plane);

	return point_from_line3d(point, &plane->n, t, result);
}

/* ---------- code/c_portal_path_shortener */

/* Moves a point between its neighbors to where the way through the portal is shortest. */
void c_portal_path_shortener::move_point(long point_index)
{
	if (point_index == 0)
	{
		real_point3d relax_point;

		set_point(project_point_onto_plane3d(&m_points[point_index + 1], &m_portals[point_index + 1].plane, &relax_point), point_index);
	}
	else if (point_index == m_point_count - 1)
	{
		real_point3d relax_point;

		set_point(project_point_onto_plane3d(&m_points[point_index - 1], &m_portals[point_index - 1].plane, &relax_point), point_index);
	}
	else
	{
		s_path_portal const &portal = m_portals[point_index];
		real_point3d start_point = m_points[point_index - 1];
		real_point3d end_point = m_points[point_index + 1];
		real_vector3d direction;
		real plane_dot_direction;

		vector_from_points3d(&start_point, &end_point, &direction);
		plane_dot_direction = dot_product3d(&portal.plane.n, &direction);

		real t = REAL_MAX;

		if (plane_dot_direction != 0.0f)
		{
			t = vector_intersect_plane3d(&start_point, &direction, &portal.plane);
		}

		real distance = normalize3d(&direction);

		if (IN_RANGE(t, 0.0f, 1.0f) || realcmp(plane_dot_direction, distance))
		{
			real_point3d projected_point;

			point_from_line3d(&start_point, &direction, t * distance, &projected_point);
			set_point(&projected_point, point_index);
		}
		else
		{
			real_matrix4x3 relax_transform = *global_identity4x3;

			/* to a space with the middle of both neighbors at the origin and both on the x axis */
			{
				real_point3d midpoint;
				real_point3d adjusted_start_point;
				real_point3d adjusted_midpoint;
				real adjusted_distance;

				points_interpolate(&start_point, &end_point, 0.5f, &midpoint);
				negate_vector3d((real_vector3d *)&midpoint, (real_vector3d *)&relax_transform.position);
				matrix4x3_transform_point(&relax_transform, &start_point, &adjusted_start_point);
				matrix4x3_transform_point(&relax_transform, &midpoint, &adjusted_midpoint);
				adjusted_distance = distance3d(global_origin3d, &adjusted_start_point);

				match_assert(THIS_FILE, 161, realcmp(adjusted_distance, distance/2.0f));
			}

			if (distance > 0.0f)
			{
				real_matrix4x3 line_transform;

				matrix4x3_rotation_between_vectors(&line_transform, &direction, global_forward3d);
				matrix4x3_multiply(&line_transform, &relax_transform, &relax_transform);
			}

			{
				real_vector3d adjusted_normal;
				real_matrix4x3 plane_transform;
				real angle;

				/* the normal of the portal into the xy plane */
				matrix4x3_transform_normal(&relax_transform, &portal.plane.n, &adjusted_normal);
				angle = -arctangent(adjusted_normal.k, adjusted_normal.j);
				matrix4x3_rotation_from_axis_and_angle(&plane_transform, global_forward3d, sine(angle), cosine(angle));
				matrix4x3_multiply(&plane_transform, &relax_transform, &relax_transform);
			}

			real_point3d adjusted_start_point;
			real_point3d adjusted_end_point;
			real_plane3d relax_plane;

			matrix4x3_transform_point(&relax_transform, &start_point, &adjusted_start_point);
			matrix4x3_transform_point(&relax_transform, &end_point, &adjusted_end_point);
			matrix4x3_transform_plane(&relax_transform, &portal.plane, &relax_plane);

			real previous_distance = plane3d_distance_to_point(&portal.plane, &start_point);
			real next_distance = plane3d_distance_to_point(&portal.plane, &end_point);
			real length;

			if (previous_distance < next_distance)
			{
				real_point3d reference_point;

				project_point_onto_plane3d(&adjusted_start_point, &relax_plane, &reference_point);
				length = distance3d(&adjusted_end_point, &reference_point) + previous_distance;
			}
			else
			{
				real_point3d reference_point;

				project_point_onto_plane3d(&adjusted_end_point, &relax_plane, &reference_point);
				length = distance3d(&adjusted_start_point, &reference_point) + next_distance;
			}

			/* where an ellipse with the neighbors as its foci touches the line of the plane */
			length = length / 2.0f;

			real half_length_squared = length * length;
			real minor_axis_squared = half_length_squared - distance_squared3d(&adjusted_start_point, &adjusted_end_point);
			real slope;
			real intercept;

			if (relax_plane.n.j != 0.0f)
			{
				slope = -relax_plane.n.i / relax_plane.n.j;
				intercept = -relax_plane.d / relax_plane.n.j;
			}
			else
			{
				slope = -relax_plane.n.i / k_real_epsilon;
				intercept = -relax_plane.d / k_real_epsilon;
			}

			real_point3d approximate_closest_point;

			approximate_closest_point.x = (-half_length_squared * intercept * slope) / (slope * slope * half_length_squared + minor_axis_squared);
			approximate_closest_point.y = slope * approximate_closest_point.x + intercept;
			approximate_closest_point.z = 0.0f;

			matrix4x3_inverse_transform_point(&relax_transform, &approximate_closest_point, &approximate_closest_point);
			set_point(&approximate_closest_point, point_index);
		}
	}
}

/* Takes the closest point in the portal. */
void c_portal_path_shortener::set_point(real_point3d const *point, long point_index)
{
	s_path_portal const &portal = m_portals[point_index];
	real_point3d projected_point;
	real_point2d original_projected_point2d;
	real closest_distance_squared;
	real_point2d projected_point2d;
	real_vector2d relax_direction2d;

	project_point_onto_plane3d(point, &portal.plane, &projected_point);
	project_point3d(&projected_point, portal.projection, portal.projection_sign, &original_projected_point2d);
	closest_distance_squared = REAL_MAX;
	projected_point2d = original_projected_point2d;
	vector_from_points2d(&portal.projected_centroid, &projected_point2d, &relax_direction2d);

	for (long vertex_index = 0; vertex_index < portal.vertex_count; vertex_index++)
	{
		long next_vertex_index = (vertex_index + 1) % portal.vertex_count;
		real_plane2d clipping_plane;

		plane2d_from_points(&clipping_plane, &portal.projected_vertices[vertex_index], &portal.projected_vertices[next_vertex_index]);

		real t = dot_product2d(&relax_direction2d, &clipping_plane.n) != 0.0f ? vector_intersect_plane2d(&portal.projected_centroid, &relax_direction2d, &clipping_plane) : REAL_MAX;

		if (t > 0.0f && t < 1.0f)
		{
			real_point2d clipped_point2d;
			real_vector2d clipped_point_vector2d;
			real_vector2d line_vector2d;

			project_point_onto_plane2d(&original_projected_point2d, &clipping_plane, &clipped_point2d);

			real distance_squared = distance_squared2d(&portal.projected_centroid, &clipped_point2d);

			if (distance_squared < closest_distance_squared)
			{
				vector_from_points2d(&portal.projected_vertices[vertex_index], &clipped_point2d, &clipped_point_vector2d);
				vector_from_points2d(&portal.projected_vertices[vertex_index], &portal.projected_vertices[next_vertex_index], &line_vector2d);

				real edge_length = normalize2d(&line_vector2d);
				real edge_distance = dot_product2d(&clipped_point_vector2d, &line_vector2d);

				edge_distance = PIN(edge_distance, 0.0f, edge_length);
				point_from_line2d(&portal.projected_vertices[vertex_index], &line_vector2d, edge_distance, &projected_point2d);
				closest_distance_squared = distance_squared;
			}
		}
	}

	project_point2d(&projected_point2d, &portal.plane, portal.projection, portal.projection_sign, &m_points[point_index]);
}

void c_portal_path_shortener::build(structure_bsp *structure, c_portal_path const *path)
{
	m_point_count = path->count();

	if (TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 42, structure)->collision_bsp, 0, collision_bsp)->bsp3d.planes.count == 0)
	{
		return;
	}

	for (long point_index = 0; point_index < m_point_count; point_index++)
	{
		cluster_portal *portal = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 49, structure)->cluster_portals, *path->get(point_index), cluster_portal);

		m_points[point_index] = portal->centroid;
		m_portals[point_index].centroid = portal->centroid;
		m_portals[point_index].bounding_radius = portal->bounding_radius;

		/* a portal without a plane of the bsp gets the first one */
		if (!IN_RANGE(portal->plane_index, 0, TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 53, structure)->collision_bsp, 0, collision_bsp)->bsp3d.planes.count - 1))
		{
			portal->plane_index = 0;
		}

		m_portals[point_index].plane = *TAG_BLOCK_GET_ELEMENT(&TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 59, structure)->collision_bsp, 0, collision_bsp)->bsp3d.planes, portal->plane_index, real_plane3d);
		m_portals[point_index].vertex_count = portal->vertices.count;
		m_portals[point_index].projection = projection_from_vector3d(&m_portals[point_index].plane.n);
		m_portals[point_index].projection_sign = projection_sign_from_vector3d(&m_portals[point_index].plane.n, m_portals[point_index].projection);
		project_polygon3d(portal->vertices.count, TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 67, portal)->vertices, 0, real_point3d), m_portals[point_index].projection, m_portals[point_index].projection_sign, m_portals[point_index].projected_vertices.get_elements());
		project_point3d(&portal->centroid, m_portals[point_index].projection, m_portals[point_index].projection_sign, &m_portals[point_index].projected_centroid);
		std::copy(
			TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 79, portal)->vertices, 0, real_point3d),
			TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 80, portal)->vertices, 0, real_point3d) + portal->vertices.count,
			m_portals[point_index].vertices.get_elements());
	}

	for (long iteration_index = 0; iteration_index < 1; iteration_index++)
	{
		for (long point_index = 0; point_index < m_point_count; point_index++)
		{
			move_point(point_index);
		}
	}
}

real c_portal_path_shortener::get_length() const
{
	real length = 0.0f;

	for (long point_index = 0; point_index < m_point_count - 1; point_index++)
	{
		length += distance3d(&m_points[point_index], &m_points[point_index + 1]);
	}

	return length;
}

/* ---------- code/c_portal_path_finder */

/* The clusters that are only reached through one side of the starting portal. */
void c_portal_path_finder::get_cluster_sets(structure_bsp *structure, c_cluster_flags *out_front_cluster_set, c_cluster_flags *out_back_cluster_set)
{
	match_assert(THIS_FILE, 374, out_front_cluster_set);
	match_assert(THIS_FILE, 375, out_back_cluster_set);

	out_front_cluster_set->clear();
	out_back_cluster_set->clear();

	c_cluster_flags decommitted_clusters;
	c_static_array<long, MAXIMUM_CLUSTERS_PER_STRUCTURE> cluster_sides;

	cluster_sides.set_all(0);
	decommitted_clusters.clear();

	for (long portal_index = 0; portal_index < structure->cluster_portals.count; portal_index++)
	{
		if (m_shortest_portal_distances[portal_index] < REAL_MAX && portal_index != m_starting_portal_index && m_path_starting_cluster_index_indices[portal_index] != NONE)
		{
			cluster_portal *portal = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 391, structure)->cluster_portals, portal_index, cluster_portal);
			long starting_cluster_index_index = m_path_starting_cluster_index_indices[portal_index];
			long side = starting_cluster_index_index == 0 ? 1 : -1;

			if (cluster_sides[portal->cluster_indices[0]] == 0)
			{
				cluster_sides[portal->cluster_indices[0]] = side;
			}
			else if (cluster_sides[portal->cluster_indices[0]] != side)
			{
				decommitted_clusters.set(portal->cluster_indices[0], true);
			}

			if (cluster_sides[portal->cluster_indices[1]] == 0)
			{
				cluster_sides[portal->cluster_indices[1]] = side;
			}
			else if (cluster_sides[portal->cluster_indices[1]] != side)
			{
				decommitted_clusters.set(portal->cluster_indices[1], true);
			}
		}
	}

	for (long cluster_index = 0; cluster_index < structure->clusters.count; cluster_index++)
	{
		if (!decommitted_clusters.test(cluster_index))
		{
			if (cluster_sides[cluster_index] > 0)
			{
				out_front_cluster_set->set(cluster_index, true);
			}
			else if (cluster_sides[cluster_index] < 0)
			{
				out_back_cluster_set->set(cluster_index, true);
			}
		}
	}
}

void c_portal_path_finder::find_paths(structure_bsp *structure, long starting_portal_index, long first_portal_index)
{
	m_visited_portals.clear();
	m_shortest_portal_distances.set_all(REAL_MAX);
	m_shortest_portal_distances[starting_portal_index] = 0.0f;
	m_path_starting_cluster_index_indices.set_all(NONE);
	m_deafened_portals.clear();

	for (long path_index = first_portal_index; path_index < structure->cluster_portals.count; path_index++)
	{
		m_shortest_portal_paths[path_index].clear();
	}

	m_starting_cluster_index_index = NONE;
	m_starting_portal_index = starting_portal_index;

	traverse(structure, starting_portal_index, 0.0f, false);

	for (long path_index = first_portal_index; path_index < structure->cluster_portals.count; path_index++)
	{
		if (m_shortest_portal_distances[path_index] < REAL_MAX && path_index != starting_portal_index)
		{
			match_assert(THIS_FILE, 460, *m_shortest_portal_paths[path_index].get(0)==starting_portal_index);
			match_assert(THIS_FILE, 461, m_path_starting_cluster_index_indices[path_index]!=NONE);

			m_path_shortener.build(structure, &m_shortest_portal_paths[path_index]);
			m_shortest_portal_distances[path_index] = m_path_shortener.get_length();
		}
	}

	m_valid = true;
}

void c_portal_path_finder::traverse(structure_bsp *structure, long portal_index, real distance, bool deafened)
{
	if (!m_visited_portals.test(portal_index) && distance < MAXIMUM_PORTAL_PATH_DISTANCE)
	{
		cluster_portal *portal = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 509, structure)->cluster_portals, portal_index, cluster_portal);

		if (!TEST_FLAG(portal->flags, _cluster_portal_no_way_bit) && !TEST_FLAG(portal->flags, _cluster_portal_blocks_sound_bit))
		{
			bool path_deafened = deafened || TEST_FLAG(portal->flags, _cluster_portal_ai_deafening_bit);

			m_visited_portals.set(portal_index, true);
			m_portal_path.push_back(portal_index);

			for (long cluster_index_index = 0; cluster_index_index < NUMBEROF(portal->cluster_indices); cluster_index_index++)
			{
				if (portal_index == m_starting_portal_index)
				{
					m_starting_cluster_index_index = cluster_index_index;
				}

				long cluster_index = portal->cluster_indices[cluster_index_index];
				bool blocked =
					(TEST_FLAG(portal->flags, _cluster_portal_one_way_bit) && portal->cluster_indices[0] == cluster_index) ||
					(TEST_FLAG(portal->flags, _cluster_portal_one_way_reversed_bit) && portal->cluster_indices[1] == cluster_index);

				if (!blocked)
				{
					if (cluster_index < 0 || cluster_index >= structure->clusters.count)
					{
						continue;
					}

					structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 536, structure)->clusters, cluster_index, structure_cluster);

					if (!cluster)
					{
						continue;
					}

					for (long cluster_portal_index = 0; cluster_portal_index < cluster->portal_indices.count; cluster_portal_index++)
					{
						short next_portal_index = *TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 543, cluster)->portal_indices, cluster_portal_index, short);

						if (next_portal_index < 0 || next_portal_index >= MAXIMUM_CLUSTER_PORTALS_PER_STRUCTURE)
						{
							continue;
						}

						if (!m_visited_portals.test(next_portal_index) && next_portal_index != portal_index)
						{
							if (next_portal_index >= structure->cluster_portals.count)
							{
								continue;
							}

							cluster_portal *next_portal = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 556, structure)->cluster_portals, next_portal_index, cluster_portal);
							bool next_blocked =
								TEST_FLAG(next_portal->flags, _cluster_portal_no_way_bit) ||
								TEST_FLAG(next_portal->flags, _cluster_portal_blocks_sound_bit) ||
								(TEST_FLAG(next_portal->flags, _cluster_portal_one_way_bit) && next_portal->cluster_indices[0] == cluster_index) ||
								(TEST_FLAG(next_portal->flags, _cluster_portal_one_way_reversed_bit) && next_portal->cluster_indices[1] == cluster_index);

							if (!next_blocked)
							{
								real portal_distance = get_portal_to_portal_distance(structure, portal_index, next_portal_index);
								real next_distance = distance + portal_distance;

								if (next_distance < m_shortest_portal_distances[next_portal_index])
								{
									m_deafened_portals.set(next_portal_index, path_deafened);
									m_shortest_portal_distances[next_portal_index] = next_distance;
									m_shortest_portal_paths[next_portal_index] = m_portal_path;
									m_shortest_portal_paths[next_portal_index].push_back(next_portal_index);
									m_path_starting_cluster_index_indices[next_portal_index] = m_starting_cluster_index_index;
									traverse(structure, next_portal_index, next_distance, path_deafened);
								}
							}
						}
					}
				}
			}

			match_assert(THIS_FILE, 584, *m_portal_path.get_top()==portal_index);

			m_portal_path.pop();
			m_visited_portals.set(portal_index, false);
		}
	}
}

real c_portal_path_finder::get_portal_to_portal_distance(structure_bsp *structure, long portal0_index, long portal1_index)
{
	long index = MIN(portal0_index, portal1_index) * structure->cluster_portals.count + MAX(portal0_index, portal1_index);

	if (!m_valid_portal_to_portal_distances.test(index))
	{
		m_portal_to_portal_distances[index] = compute_portal_to_portal_distance(structure, portal0_index, portal1_index);
		m_valid_portal_to_portal_distances.set(index, true);
	}

	return m_portal_to_portal_distances[index];
}

real c_portal_path_finder::compute_portal_to_portal_distance(structure_bsp *structure, long portal0_index, long portal1_index)
{
	cluster_portal *portal0 = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 493, structure)->cluster_portals, portal0_index, cluster_portal);
	cluster_portal *portal1 = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 494, structure)->cluster_portals, portal1_index, cluster_portal);

	return distance3d(&portal0->centroid, &portal1->centroid);
}

/* ---------- public code */

bool build_new_audibility(structure_bsp *structure)
{
	bool success = false;

	if (structure_audibility_new(structure))
	{
		boost::scoped_ptr<c_portal_path_finder> audibility_builder(new c_portal_path_finder);
		index_pair_distances portal_pair_distance_map;
		index_pair_set portal_pair_ai_blocking_set;

		progress_new(c_string_resource(0x134c).c_str());

		for (long portal_index = 0, door_index = 0; portal_index < structure->cluster_portals.count; portal_index++)
		{
			progress_update(portal_index, structure->cluster_portals.count);

			audibility_builder->find_paths(structure, portal_index, portal_index);
			portal_pair_distance_map[std::make_pair(portal_index, portal_index)] = 0.0f;

			cluster_portal *portal = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 644, structure)->cluster_portals, portal_index, cluster_portal);

			if (TEST_FLAG(portal->flags, _cluster_portal_door_bit))
			{
				c_cluster_flags front_pas;
				c_cluster_flags back_pas;

				audibility_builder->get_cluster_sets(structure, &front_pas, &back_pas);
				structure_set_door_portal_pas(structure, door_index, &front_pas, &back_pas);
				door_index++;
			}

			for (long other_portal_index = portal_index + 1; other_portal_index < structure->cluster_portals.count; other_portal_index++)
			{
				real distance = audibility_builder->get_distance(other_portal_index);

				portal_pair_distance_map[std::make_pair(portal_index, other_portal_index)] = distance;
				portal_pair_distance_map[std::make_pair(other_portal_index, portal_index)] = distance;

				if (audibility_builder->is_deafened(other_portal_index))
				{
					portal_pair_ai_blocking_set.insert(std::make_pair(portal_index, other_portal_index));
					portal_pair_ai_blocking_set.insert(std::make_pair(other_portal_index, portal_index));
				}
			}
		}

		progress_done();
		progress_new(c_string_resource(0x134d).c_str());

		for (long cluster_index = 0; cluster_index < structure->clusters.count; cluster_index++)
		{
			structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 676, structure)->clusters, cluster_index, structure_cluster);
			c_static_flags<k_maximum_machine_door_portal_associations> door_flags;

			door_flags.clear();

			long door_occluder_index = 0;

			for (long portal_index = 0; portal_index < structure->cluster_portals.count; portal_index++)
			{
				cluster_portal *portal = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 683, structure)->cluster_portals, portal_index, cluster_portal);

				if (TEST_FLAG(portal->flags, _cluster_portal_door_bit))
				{
					for (long cluster_portal_index = 0; cluster_portal_index < cluster->portal_indices.count; cluster_portal_index++)
					{
						long other_portal_index = *TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 689, cluster)->portal_indices, cluster_portal_index, short);
						index_pair portal_key = std::make_pair(other_portal_index, portal_index);

						if (portal_pair_distance_map[portal_key] < k_maximum_door_distance && structure_cluster_is_in_door_pas(structure, door_occluder_index, cluster_index))
						{
							door_flags.set(door_occluder_index, true);
							break;
						}
					}

					door_occluder_index++;
				}
			}

			if (door_occluder_index > 0)
			{
				structure_set_cluster_potential_door_set(structure, cluster_index, &door_flags);
			}
		}

		progress_done();
		progress_new(c_string_resource(0x134e).c_str());

		{
			index_pair_distances cluster_pair_distances_map;

			for (long cluster0_index = 0; cluster0_index < structure->clusters.count; cluster0_index++)
			{
				structure_cluster *start_cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 717, structure)->clusters, cluster0_index, structure_cluster);

				for (long cluster1_index = cluster0_index + 1; cluster1_index < structure->clusters.count; cluster1_index++)
				{
					structure_cluster *end_cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 720, structure)->clusters, cluster1_index, structure_cluster);
					real cluster_distance = REAL_MAX;
					bool ai_deafening = true;

					for (long index0 = 0; index0 < start_cluster->portal_indices.count; index0++)
					{
						long portal0_index = *TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 728, start_cluster)->portal_indices, index0, short);

						for (long index1 = 0; index1 < end_cluster->portal_indices.count; index1++)
						{
							long portal1_index = *TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 731, end_cluster)->portal_indices, index1, short);
							index_pair portal_key = std::make_pair(portal0_index, portal1_index);
							bool deafened = portal_pair_ai_blocking_set.find(portal_key) != portal_pair_ai_blocking_set.end();
							real portal_distance = portal_pair_distance_map[portal_key];

							cluster_distance = MIN(cluster_distance, portal_distance);
							ai_deafening = ai_deafening && deafened;
						}
					}

					cluster_pair_distances_map[std::make_pair(cluster0_index, cluster1_index)] = cluster_distance;
					structure_set_cluster_ai_deafening(structure, cluster0_index, cluster1_index, ai_deafening);
				}
			}

			real minimum_cluster_distance = REAL_MAX;
			real maximum_cluster_distance = 0.0f;

			for (long cluster0_index = 0; cluster0_index < structure->clusters.count; cluster0_index++)
			{
				for (long cluster1_index = cluster0_index + 1; cluster1_index < structure->clusters.count; cluster1_index++)
				{
					real cluster_distance = cluster_pair_distances_map[std::make_pair(cluster0_index, cluster1_index)];

					if (cluster_distance > MINIMUM_ENCODED_CLUSTER_DISTANCE && cluster_distance < k_maximum_encoded_cluster_distance)
					{
						minimum_cluster_distance = MIN(cluster_distance, minimum_cluster_distance);
						maximum_cluster_distance = MAX(cluster_distance, maximum_cluster_distance);
					}
				}
			}

			structure_set_cluster_distance_bounds(structure, minimum_cluster_distance, maximum_cluster_distance);

			real maximum_error = 0.0f;
			real total_error = 0.0f;
			long error_count = 0;

			for (long cluster0_index = 0; cluster0_index < structure->clusters.count; cluster0_index++)
			{
				for (long cluster1_index = cluster0_index + 1; cluster1_index < structure->clusters.count; cluster1_index++)
				{
					real cluster_distance = cluster_pair_distances_map[std::make_pair(cluster0_index, cluster1_index)];

					structure_set_cluster_distance(structure, cluster0_index, cluster1_index, cluster_distance);

					if (cluster_distance > MINIMUM_ENCODED_CLUSTER_DISTANCE && cluster_distance < k_maximum_encoded_cluster_distance)
					{
						real error = fabs(cluster_distance - structure_get_cluster_distance(structure, cluster0_index, cluster1_index));

						error_count++;
						total_error = total_error + error;
						maximum_error = MAX(maximum_error, error);
					}
				}
			}

			total_error = total_error / MAX(error_count, 1);
			maximum_error = maximum_error;
			console_printf("average cluster distance error: %.2f", total_error);
			console_printf("maximum cluster distance error: %.2f", maximum_error);
		}

		progress_done();

		success = true;
	}

	return success;
}

void rebuild_structure_audibility_argv(wchar_t **argv)
{
	char argv_char[260];

	if (!WideCharToMultiByte(CP_UTF8, 0, argv[0], NONE, argv_char, sizeof(argv_char), NULL, NULL))
	{
		match_assert(THIS_FILE, 812, false);
	}

	long structure_bsp_index = tag_load(STRUCTURE_BSP_TAG, argv_char, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_fail_silently_bit) | FLAG(_tag_load_without_children_bit));

	if (structure_bsp_index != NONE)
	{
		structure_bsp *structure = (structure_bsp *)tag_get(STRUCTURE_BSP_TAG, structure_bsp_index);

		if (build_new_audibility(structure))
		{
			console_printf("SUCCESS!");
		}
		else
		{
			error(_error_silent, c_string_resource(3747).c_str());
		}

		tag_unload(structure_bsp_index);
	}
}
