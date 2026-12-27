/* ---------- headers */

#include "architect/h2alang/h2alang.h"
#include "cseries/cseries.h"
#include "cseries/progress.h"
#include "math/real_math.h"
#include "tool/lightmaps/lightmap_intermediate_geometry.h"
#include "tool/lightmaps/lightmaps.h"
#include "tool/lightmaps/parametrized_geometry.h"

#include <queue>

/* ---------- constants */

#define THIS_FILE ".\\lightmaps\\parametrized_geometry.cpp"

/* how much the length of an edge on the texture may differ from its true length */
#define k_maximum_edge_distortion 0.2f
#define k_minimum_edge_length 0.0001f

#define k_minimum_triangle_area 0.0001f

/* a triangle this close to horizontal is laid out along the left vector instead of the up vector */
#define k_horizontal_triangle_cosine 0.99f

/* vertices lie on a grid that is this much finer than the pixels */
#define k_vertex_positions_per_pixel 32

/* how many edges of a candidate are in the parameterized geometry already */
enum
{
	_candidate_shares_no_edges = 0,
	_candidate_shares_one_edge,
	_candidate_shares_two_edges,
	_candidate_shares_three_edges
};

/* ---------- types */

/* A way to append a triangle to those that are on the texture already. */
struct s_triangle_candidate
{
	long type;
	long intermediate_triangle_index;

	/* NONE for a vertex or an edge that has to be created */
	long vertex_indices[k_vertices_per_triangle_count];
	long edge_indices[k_vertices_per_triangle_count];

	long intermediate_edge_designators[k_vertices_per_triangle_count];

	/* for a candidate that shares one edge */
	real_point2d new_vertex_point;
	long new_intermediate_vertex_index;
};

struct s_parametrize_data
{
	std::vector<bool, c_lightmap_allocator<bool> > m_triangles_visited;
	std::queue<long> m_triangles_to_visit;
	std::vector<s_triangle_candidate, c_lightmap_allocator<s_triangle_candidate> > m_current_candidates;
};

/* ---------- code */

static void snap_vertex_point(real_point2d *point);
static void separate_vertex_points(real_point2d const *ref0, real_point2d const *ref1, real_point2d *texcoord);

c_parameterized_geometry::c_parameterized_geometry()
{
	m_intermediate_geometry = NULL;
}

void c_parameterized_geometry::prepare(c_lightmap_geometry *intermediate_geometry)
{
	m_intermediate_geometry = intermediate_geometry;
	m_intermediate_triangle_triangle_indices.resize(intermediate_geometry->m_triangles.size(), NONE);
	m_intermediate_edge_edge_indices.resize(intermediate_geometry->m_edges.size(), c_lightmap_static_array<long, k_maximum_edges_per_intermediate_edge>());
}

void c_parameterized_geometry::parametrize()
{
	s_parametrize_data data;

	match_assert(THIS_FILE, 98, m_intermediate_geometry);
	match_assert(THIS_FILE, 99, m_intermediate_geometry->m_triangles.size()>0);

	lightmap_progress_new(c_string_resource(0x136d).c_str());
	data.m_triangles_visited.resize(m_intermediate_geometry->m_triangles.size(), false);

	long next_unvisited_triangle_index = next_unvisited_triangle(&data);

	while (next_unvisited_triangle_index != NONE)
	{
		std::vector<long, c_lightmap_allocator<long> > marked_but_not_added;

		match_assert(THIS_FILE, 110, data.m_triangles_to_visit.empty());

		data.m_triangles_to_visit.push(next_unvisited_triangle_index);
		data.m_triangles_visited[next_unvisited_triangle_index] = true;

		while (!data.m_triangles_to_visit.empty())
		{
			long intermediate_triangle_index = data.m_triangles_to_visit.front();
			data.m_triangles_to_visit.pop();

			data.m_current_candidates.clear();
			find_candidates(&data, intermediate_triangle_index);

			if (data.m_current_candidates.empty())
			{
				if (data.m_triangles_to_visit.empty())
				{
					place_initial_triangle(intermediate_triangle_index);
					append_neighbors(&data, intermediate_triangle_index);
				}
				else
				{
					/* it does not fit onto its neighbors: another chart can begin with it */
					marked_but_not_added.push_back(intermediate_triangle_index);
				}
			}
			else
			{
				long candidate_index = choose_candidate(&data);

				apply_candidate(&data.m_current_candidates[candidate_index]);
				append_neighbors(&data, intermediate_triangle_index);
			}
		}

		long unplaced_triangle_count = marked_but_not_added.size();

		for (long unplaced_triangle_index = 0; unplaced_triangle_index < unplaced_triangle_count; unplaced_triangle_index++)
		{
			data.m_triangles_visited[marked_but_not_added[unplaced_triangle_index]] = false;
		}

		next_unvisited_triangle_index = next_unvisited_triangle(&data);
	}

	validate();
	append_invalid_triangles(&data);
	progress_done();
}

/* The first vertex is at the origin. */
void c_parameterized_geometry::place_second_vertex(long intermediate_triangle_index, real_point2d *point)
{
	c_lightmap_triangle const *intermediate_triangle = &m_intermediate_geometry->m_triangles[intermediate_triangle_index];
	c_lightmap_mesh_triangle const *mesh_triangle = &m_intermediate_geometry->m_mesh_triangles[intermediate_triangle_index];
	real_plane3d axis_plane;
	real_point3d intersection_point;
	real_vector3d intersection_vector;
	real length = distance3d(&m_intermediate_geometry->m_vertices[mesh_triangle->m_vertex_indices[0]].m_position, &m_intermediate_geometry->m_vertices[mesh_triangle->m_vertex_indices[1]].m_position);

	length *= m_intermediate_geometry->get_triangle_lightmap_resolution_scale(intermediate_triangle_index);
	if (fabs(dot_product3d(&mesh_triangle->m_plane.n, global_up3d)) > k_horizontal_triangle_cosine)
	{
		plane3d_from_point_and_normal(&axis_plane, &m_intermediate_geometry->m_vertices[mesh_triangle->m_vertex_indices[0]].m_position, global_left3d);
	}
	else
	{
		plane3d_from_point_and_normal(&axis_plane, &m_intermediate_geometry->m_vertices[mesh_triangle->m_vertex_indices[0]].m_position, global_up3d);
	}

	real_plane3d negated_plane;

	negate_vector3d(&mesh_triangle->m_plane.n, &negated_plane.n);
	negated_plane.d = -mesh_triangle->m_plane.d;
	if (line_from_planes3d(&negated_plane, &axis_plane, &intersection_point, &intersection_vector))
	{
		real_matrix4x3 texture_space_to_world_space;
		real_vector3d transformed_point;

		normalize3d(&intersection_vector);
		matrix4x3_from_point_and_vectors(&texture_space_to_world_space, &m_intermediate_geometry->m_vertices[mesh_triangle->m_vertex_indices[0]].m_position, &intersection_vector, &negated_plane.n);
		matrix4x3_inverse_transform_point(&texture_space_to_world_space, &m_intermediate_geometry->m_vertices[mesh_triangle->m_vertex_indices[1]].m_position, (real_point3d *)&transformed_point);
		normalize3d(&transformed_point);
		scale_vector3d(&transformed_point, length, &transformed_point);
		set_real_point2d(point, transformed_point.i, transformed_point.j);
	}
	else
	{
		set_real_point2d(point, 0.0f, length);
	}

	snap_vertex_point(point);
	separate_vertex_points(global_origin2d, NULL, point);
}

void c_parameterized_geometry::place_initial_triangle(long intermediate_triangle_index)
{
	c_lightmap_triangle const *intermediate_triangle = &m_intermediate_geometry->m_triangles[intermediate_triangle_index];
	c_lightmap_mesh_triangle const *mesh_triangle = &m_intermediate_geometry->m_mesh_triangles[intermediate_triangle_index];
	long vertex_indices[k_vertices_per_triangle_count];
	long edge_indices[k_vertices_per_triangle_count];
	bool edges_flipped[k_vertices_per_triangle_count] =
	{
		TRIANGLE_EDGE_DESIGNATOR_SIDE(intermediate_triangle->m_edge_designators[0]),
		TRIANGLE_EDGE_DESIGNATOR_SIDE(intermediate_triangle->m_edge_designators[1]),
		TRIANGLE_EDGE_DESIGNATOR_SIDE(intermediate_triangle->m_edge_designators[2])
	};
	long intermediate_edge_indices[k_vertices_per_triangle_count] =
	{
		TRIANGLE_EDGE_DESIGNATOR_INDEX(intermediate_triangle->m_edge_designators[0]),
		TRIANGLE_EDGE_DESIGNATOR_INDEX(intermediate_triangle->m_edge_designators[1]),
		TRIANGLE_EDGE_DESIGNATOR_INDEX(intermediate_triangle->m_edge_designators[2])
	};

	{
		c_parameterized_vertex new_vertex0;

		new_vertex0.m_intermediate_vertex_index = mesh_triangle->m_vertex_indices[0];
		new_vertex0.m_point = *global_origin2d;
		vertex_indices[0] = m_vertices.size();
		m_vertices.push_back(new_vertex0);
	}

	{
		c_parameterized_vertex new_vertex1;

		new_vertex1.m_intermediate_vertex_index = mesh_triangle->m_vertex_indices[1];
		place_second_vertex(intermediate_triangle_index, &new_vertex1.m_point);
		vertex_indices[1] = m_vertices.size();
		m_vertices.push_back(new_vertex1);
	}

	{
		c_parameterized_edge new_edge0;

		new_edge0.m_vertex_indices[0] = edges_flipped[0] ? vertex_indices[1] : vertex_indices[0];
		new_edge0.m_vertex_indices[1] = edges_flipped[0] ? vertex_indices[0] : vertex_indices[1];
		new_edge0.m_intermediate_edge_index = intermediate_edge_indices[0];
		new_edge0.m_length = vertex_distance(vertex_indices[0], vertex_indices[1]);
		edge_indices[0] = m_edges.size();
		m_edges.push_back(new_edge0);
		add_edge_to_intermediate_edge(edge_indices[0], intermediate_edge_indices[0]);
	}

	{
		c_parameterized_vertex new_vertex2;
		long intermediate_vertex_index = mesh_triangle->m_vertex_indices[2];
		real_vector3d negated_normal;

		negate_vector3d(&m_intermediate_geometry->m_mesh_triangles[intermediate_triangle_index].m_plane.n, &negated_normal);
		place_third_vertex(&negated_normal, intermediate_triangle_index, vertex_indices[0], vertex_indices[1], intermediate_vertex_index, &new_vertex2.m_point);
		new_vertex2.m_intermediate_vertex_index = intermediate_vertex_index;
		vertex_indices[2] = m_vertices.size();
		m_vertices.push_back(new_vertex2);
	}

	{
		c_parameterized_edge new_edge1;

		new_edge1.m_vertex_indices[0] = edges_flipped[1] ? vertex_indices[2] : vertex_indices[1];
		new_edge1.m_vertex_indices[1] = edges_flipped[1] ? vertex_indices[1] : vertex_indices[2];
		new_edge1.m_intermediate_edge_index = intermediate_edge_indices[1];
		new_edge1.m_length = vertex_distance(vertex_indices[1], vertex_indices[2]);
		edge_indices[1] = m_edges.size();
		m_edges.push_back(new_edge1);
		add_edge_to_intermediate_edge(edge_indices[1], intermediate_edge_indices[1]);
	}

	{
		c_parameterized_edge new_edge2;

		new_edge2.m_vertex_indices[0] = edges_flipped[2] ? vertex_indices[0] : vertex_indices[2];
		new_edge2.m_vertex_indices[1] = edges_flipped[2] ? vertex_indices[2] : vertex_indices[0];
		new_edge2.m_intermediate_edge_index = intermediate_edge_indices[2];
		new_edge2.m_length = vertex_distance(vertex_indices[2], vertex_indices[0]);
		edge_indices[2] = m_edges.size();
		m_edges.push_back(new_edge2);
		add_edge_to_intermediate_edge(edge_indices[2], intermediate_edge_indices[2]);
	}

	{
		c_parameterized_triangle new_triangle;

		new_triangle.m_vertex_indices[0] = vertex_indices[0];
		new_triangle.m_vertex_indices[1] = vertex_indices[1];
		new_triangle.m_vertex_indices[2] = vertex_indices[2];
		new_triangle.m_edge_indices[0] = edge_indices[0];
		new_triangle.m_edge_indices[1] = edge_indices[1];
		new_triangle.m_edge_indices[2] = edge_indices[2];
		new_triangle.m_intermediate_triangle_index = intermediate_triangle_index;
		new_triangle.m_valid = true;

		long triangle_index = m_triangles.size();

		m_triangles.push_back(new_triangle);
		m_intermediate_triangle_triangle_indices[intermediate_triangle_index] = triangle_index;
		m_edges[edge_indices[0]].m_triangle_indices[edges_flipped[0] ? 1 : 0] = triangle_index;
		m_edges[edge_indices[1]].m_triangle_indices[edges_flipped[1] ? 1 : 0] = triangle_index;
		m_edges[edge_indices[2]].m_triangle_indices[edges_flipped[2] ? 1 : 0] = triangle_index;
	}
}

/* They are all equally good. */
long c_parameterized_geometry::choose_candidate(s_parametrize_data const *data)
{
	return 0;
}

void c_parameterized_geometry::apply_candidate(s_triangle_candidate *candidate)
{
	match_assert(THIS_FILE, 407, candidate);

	if (candidate)
	{
		long intermediate_triangle_index = candidate->intermediate_triangle_index;
		c_lightmap_triangle const *intermediate_triangle = &m_intermediate_geometry->m_triangles[intermediate_triangle_index];
		bool edges_flipped[k_vertices_per_triangle_count] =
		{
			TRIANGLE_EDGE_DESIGNATOR_SIDE(intermediate_triangle->m_edge_designators[0]),
			TRIANGLE_EDGE_DESIGNATOR_SIDE(intermediate_triangle->m_edge_designators[1]),
			TRIANGLE_EDGE_DESIGNATOR_SIDE(intermediate_triangle->m_edge_designators[2])
		};
		long intermediate_edge_indices[k_vertices_per_triangle_count] =
		{
			TRIANGLE_EDGE_DESIGNATOR_INDEX(intermediate_triangle->m_edge_designators[0]),
			TRIANGLE_EDGE_DESIGNATOR_INDEX(intermediate_triangle->m_edge_designators[1]),
			TRIANGLE_EDGE_DESIGNATOR_INDEX(intermediate_triangle->m_edge_designators[2])
		};
		long edge_triangle_sides[k_vertices_per_triangle_count] = {edges_flipped[0] ? 1 : 0, edges_flipped[1] ? 1 : 0, edges_flipped[2] ? 1 : 0};
		long side_index;

		if (candidate->type == _candidate_shares_one_edge)
		{
			long new_vertex_corner = candidate->vertex_indices[0] == NONE ? 0 : (candidate->vertex_indices[1] == NONE ? 1 : 2);

			match_assert(THIS_FILE, 437, candidate->vertex_indices[new_vertex_corner]==NONE);
			match_assert(THIS_FILE, 438, candidate->new_intermediate_vertex_index!=NONE);

			long vertex_index;
			c_parameterized_vertex new_vertex;

			new_vertex.m_intermediate_vertex_index = candidate->new_intermediate_vertex_index;
			new_vertex.m_point = candidate->new_vertex_point;
			vertex_index = m_vertices.size();
			m_vertices.push_back(new_vertex);
			candidate->vertex_indices[new_vertex_corner] = vertex_index;
		}

		match_assert(THIS_FILE, 449, candidate->vertex_indices[0]!=NONE && candidate->vertex_indices[1]!=NONE && candidate->vertex_indices[2]!=NONE);

		for (side_index = 0; side_index < k_vertices_per_triangle_count; side_index++)
		{
			if (candidate->edge_indices[side_index] == NONE)
			{
				long edge_index;
				c_parameterized_edge new_edge;
				long vertex_index0 = candidate->vertex_indices[side_index];
				long vertex_index1 = candidate->vertex_indices[(side_index + 1) % k_vertices_per_triangle_count];

				new_edge.m_intermediate_edge_index = intermediate_edge_indices[side_index];
				new_edge.m_vertex_indices[0] = edges_flipped[side_index] ? vertex_index1 : vertex_index0;
				new_edge.m_vertex_indices[1] = edges_flipped[side_index] ? vertex_index0 : vertex_index1;
				new_edge.m_length = vertex_distance(vertex_index0, vertex_index1);
				edge_index = m_edges.size();
				m_edges.push_back(new_edge);
				candidate->edge_indices[side_index] = edge_index;
				add_edge_to_intermediate_edge(edge_index, intermediate_edge_indices[side_index]);
			}
		}

		match_assert(THIS_FILE, 474, candidate->edge_indices[0]!=NONE && candidate->edge_indices[1]!=NONE && candidate->edge_indices[2]!=NONE);

		c_parameterized_triangle new_triangle;

		new_triangle.m_intermediate_triangle_index = candidate->intermediate_triangle_index;
		new_triangle.m_vertex_indices[0] = candidate->vertex_indices[0];
		new_triangle.m_vertex_indices[1] = candidate->vertex_indices[1];
		new_triangle.m_vertex_indices[2] = candidate->vertex_indices[2];
		new_triangle.m_edge_indices[0] = candidate->edge_indices[0];
		new_triangle.m_edge_indices[1] = candidate->edge_indices[1];
		new_triangle.m_edge_indices[2] = candidate->edge_indices[2];
		new_triangle.m_valid = true;

		long triangle_index = m_triangles.size();

		m_triangles.push_back(new_triangle);
		m_intermediate_triangle_triangle_indices[candidate->intermediate_triangle_index] = triangle_index;

		match_assert(THIS_FILE, 495, m_edges[candidate->edge_indices[0]].m_triangle_indices[edge_triangle_sides[0]]==NONE);
		m_edges[candidate->edge_indices[0]].m_triangle_indices[edge_triangle_sides[0]] = triangle_index;
		match_assert(THIS_FILE, 497, m_edges[candidate->edge_indices[1]].m_triangle_indices[edge_triangle_sides[1]]==NONE);
		m_edges[candidate->edge_indices[1]].m_triangle_indices[edge_triangle_sides[1]] = triangle_index;
		match_assert(THIS_FILE, 499, m_edges[candidate->edge_indices[2]].m_triangle_indices[edge_triangle_sides[2]]==NONE);
		m_edges[candidate->edge_indices[2]].m_triangle_indices[edge_triangle_sides[2]] = triangle_index;
	}
}

void c_parameterized_geometry::add_edge_to_intermediate_edge(long edge_index, long intermediate_edge_index)
{
	m_intermediate_edge_edge_indices[intermediate_edge_index].push_back(edge_index);
	if (m_intermediate_geometry->m_edges[intermediate_edge_index].m_shared_edge_index != NONE)
	{
		long shared_edge_index = m_intermediate_geometry->m_edges[intermediate_edge_index].m_shared_edge_index;

		m_intermediate_edge_edge_indices[shared_edge_index].push_back(edge_index);
	}
}

long c_parameterized_geometry::next_unvisited_triangle(s_parametrize_data *data)
{
	long intermediate_triangle_count = m_intermediate_geometry->m_triangles.size();
	long intermediate_triangle_index;

	for (intermediate_triangle_index = 0; intermediate_triangle_index < intermediate_triangle_count; intermediate_triangle_index++)
	{
		if (!data->m_triangles_visited[intermediate_triangle_index] && m_intermediate_geometry->m_mesh_triangles[intermediate_triangle_index].is_opaque())
		{
			break;
		}
	}

	lightmap_progress_update(intermediate_triangle_index, intermediate_triangle_count);
	if (intermediate_triangle_index == intermediate_triangle_count)
	{
		intermediate_triangle_index = NONE;
	}

	return intermediate_triangle_index;
}

void c_parameterized_geometry::append_invalid_triangles(s_parametrize_data *data)
{
	long intermediate_triangle_count = m_intermediate_geometry->m_triangles.size();

	for (long intermediate_triangle_index = 0; intermediate_triangle_index < intermediate_triangle_count; intermediate_triangle_index++)
	{
		if (!data->m_triangles_visited[intermediate_triangle_index] && !m_intermediate_geometry->m_mesh_triangles[intermediate_triangle_index].is_valid())
		{
			c_parameterized_triangle new_triangle;

			new_triangle.m_intermediate_triangle_index = intermediate_triangle_index;
			new_triangle.m_vertex_indices[0] = NONE;
			new_triangle.m_vertex_indices[1] = NONE;
			new_triangle.m_vertex_indices[2] = NONE;
			new_triangle.m_edge_indices[0] = NONE;
			new_triangle.m_edge_indices[1] = NONE;
			new_triangle.m_edge_indices[2] = NONE;
			new_triangle.m_valid = false;

			long triangle_index = m_triangles.size();

			m_triangles.push_back(new_triangle);
			m_intermediate_triangle_triangle_indices[intermediate_triangle_index] = triangle_index;
		}
	}
}

void c_parameterized_geometry::append_neighbors(s_parametrize_data *data, long intermediate_triangle_index)
{
	c_lightmap_triangle const *intermediate_triangle = &m_intermediate_geometry->m_triangles[intermediate_triangle_index];

	for (long side_index = 0; side_index < k_vertices_per_triangle_count; side_index++)
	{
		long edge_designator = intermediate_triangle->m_edge_designators[side_index];

		match_assert(THIS_FILE, 594, edge_designator!=NONE);

		long intermediate_edge_index = TRIANGLE_EDGE_DESIGNATOR_INDEX(edge_designator);
		c_lightmap_edge const *intermediate_edge = &m_intermediate_geometry->m_edges[intermediate_edge_index];
		long other_triangle_index = m_intermediate_geometry->other_triangle_index_from_edge(intermediate_edge_index, intermediate_triangle_index, TRIANGLE_EDGE_DESIGNATOR_SIDE(edge_designator));

		if (other_triangle_index != NONE && !data->m_triangles_visited[other_triangle_index])
		{
			data->m_triangles_to_visit.push(other_triangle_index);
			data->m_triangles_visited[other_triangle_index] = true;
		}
	}
}

/* Tries every combination of the edges that the three intermediate edges have become so far. */
void c_parameterized_geometry::find_candidates(s_parametrize_data *data, long intermediate_triangle_index)
{
	match_assert(THIS_FILE, 617, intermediate_triangle_index!=NONE);
	match_assert(THIS_FILE, 618, data->m_current_candidates.empty());

	if (intermediate_triangle_index != NONE)
	{
		c_lightmap_triangle const *intermediate_triangle = &m_intermediate_geometry->m_triangles[intermediate_triangle_index];
		long intermediate_edge_designators[k_vertices_per_triangle_count] =
		{
			intermediate_triangle->m_edge_designators[0],
			intermediate_triangle->m_edge_designators[1],
			intermediate_triangle->m_edge_designators[2]
		};
		long edge_indices[k_vertices_per_triangle_count];
		c_lightmap_static_array<long, k_maximum_edges_per_intermediate_edge> const &edge0_indices = m_intermediate_edge_edge_indices[TRIANGLE_EDGE_DESIGNATOR_INDEX(intermediate_edge_designators[0])];
		c_lightmap_static_array<long, k_maximum_edges_per_intermediate_edge> const &edge1_indices = m_intermediate_edge_edge_indices[TRIANGLE_EDGE_DESIGNATOR_INDEX(intermediate_edge_designators[1])];
		c_lightmap_static_array<long, k_maximum_edges_per_intermediate_edge> const &edge2_indices = m_intermediate_edge_edge_indices[TRIANGLE_EDGE_DESIGNATOR_INDEX(intermediate_edge_designators[2])];
		long edge0_count = edge0_indices.size();
		long edge1_count = edge1_indices.size();
		long edge2_count = edge2_indices.size();

		for (long i = 0; i <= edge0_count; i++)
		{
			edge_indices[0] = i == edge0_count ? NONE : edge0_indices[i];

			for (long j = 0; j <= edge1_count; j++)
			{
				edge_indices[1] = j == edge1_count ? NONE : edge1_indices[j];

				for (long k = 0; k <= edge2_count; k++)
				{
					edge_indices[2] = k == edge2_count ? NONE : edge2_indices[k];

					s_triangle_candidate candidate;

					candidate.type = _candidate_shares_no_edges;
					candidate.intermediate_triangle_index = intermediate_triangle_index;

					if (permutation_is_valid(edge_indices, intermediate_edge_designators, &candidate) && candidate_is_valid(&candidate))
					{
						data->m_current_candidates.push_back(candidate);
					}
				}
			}
		}
	}
}

/* Whether the edges meet each other in shared vertices; fills in the candidate. */
bool c_parameterized_geometry::permutation_is_valid(long *edge_indices, long *intermediate_edge_designators, s_triangle_candidate *candidate)
{
	bool valid = false;

	match_assert(THIS_FILE, 681, edge_indices);
	match_assert(THIS_FILE, 682, intermediate_edge_designators);
	match_assert(THIS_FILE, 683, candidate);

	if (edge_indices[0] != NONE || edge_indices[1] != NONE || edge_indices[2] != NONE)
	{
		if (edge_indices[0] != NONE)
		{
			if (edge_indices[1] != NONE)
			{
				if (edge_indices[2] != NONE)
				{
					long vertex_index0 = shared_vertex_index(edge_indices[2], edge_indices[0]);
					long vertex_index1 = shared_vertex_index(edge_indices[0], edge_indices[1]);
					long vertex_index2 = shared_vertex_index(edge_indices[1], edge_indices[2]);

					if (vertex_index0 != NONE && vertex_index1 != NONE && vertex_index2 != NONE)
					{
						candidate->vertex_indices[0] = vertex_index0;
						candidate->vertex_indices[1] = vertex_index1;
						candidate->vertex_indices[2] = vertex_index2;
						valid = true;
						candidate->type = _candidate_shares_three_edges;
					}
				}
				else
				{
					long shared_index = shared_vertex_index(edge_indices[0], edge_indices[1]);

					if (shared_index != NONE)
					{
						candidate->vertex_indices[0] = m_edges[edge_indices[0]].other_vertex_index(shared_index);
						candidate->vertex_indices[1] = shared_index;
						candidate->vertex_indices[2] = m_edges[edge_indices[1]].other_vertex_index(shared_index);
						valid = true;
						candidate->type = _candidate_shares_two_edges;
					}
				}
			}
			else
			{
				if (edge_indices[2] != NONE)
				{
					long shared_index = shared_vertex_index(edge_indices[2], edge_indices[0]);

					if (shared_index != NONE)
					{
						candidate->vertex_indices[0] = shared_index;
						candidate->vertex_indices[1] = m_edges[edge_indices[0]].other_vertex_index(shared_index);
						candidate->vertex_indices[2] = m_edges[edge_indices[2]].other_vertex_index(shared_index);
						valid = true;
						candidate->type = _candidate_shares_two_edges;
					}
				}
				else
				{
					bool edge_side = TRIANGLE_EDGE_DESIGNATOR_SIDE(intermediate_edge_designators[0]);
					c_parameterized_edge const *edge = &m_edges[edge_indices[0]];

					candidate->vertex_indices[0] = edge->m_vertex_indices[edge_side ? 1 : 0];
					candidate->vertex_indices[1] = edge->m_vertex_indices[edge_side ? 0 : 1];
					candidate->vertex_indices[2] = NONE;

					c_lightmap_edge const *intermediate_edge = &m_intermediate_geometry->m_edges[TRIANGLE_EDGE_DESIGNATOR_INDEX(intermediate_edge_designators[1])];
					bool intermediate_edge_side = TRIANGLE_EDGE_DESIGNATOR_SIDE(intermediate_edge_designators[1]);

					candidate->new_intermediate_vertex_index = intermediate_edge->m_vertex_indices[intermediate_edge_side ? 0 : 1];
					valid = true;
					candidate->type = _candidate_shares_one_edge;
				}
			}
		}
		else
		{
			if (edge_indices[1] != NONE)
			{
				if (edge_indices[2] != NONE)
				{
					long shared_index = shared_vertex_index(edge_indices[1], edge_indices[2]);

					if (shared_index != NONE)
					{
						candidate->vertex_indices[0] = m_edges[edge_indices[2]].other_vertex_index(shared_index);
						candidate->vertex_indices[1] = m_edges[edge_indices[1]].other_vertex_index(shared_index);
						candidate->vertex_indices[2] = shared_index;
						valid = true;
						candidate->type = _candidate_shares_two_edges;
					}
				}
				else
				{
					bool edge_side = TRIANGLE_EDGE_DESIGNATOR_SIDE(intermediate_edge_designators[1]);
					c_parameterized_edge const *edge = &m_edges[edge_indices[1]];

					candidate->vertex_indices[0] = NONE;
					candidate->vertex_indices[1] = edge->m_vertex_indices[edge_side ? 1 : 0];
					candidate->vertex_indices[2] = edge->m_vertex_indices[edge_side ? 0 : 1];

					c_lightmap_edge const *intermediate_edge = &m_intermediate_geometry->m_edges[TRIANGLE_EDGE_DESIGNATOR_INDEX(intermediate_edge_designators[2])];
					bool intermediate_edge_side = TRIANGLE_EDGE_DESIGNATOR_SIDE(intermediate_edge_designators[2]);

					candidate->new_intermediate_vertex_index = intermediate_edge->m_vertex_indices[intermediate_edge_side ? 0 : 1];
					valid = true;
					candidate->type = _candidate_shares_one_edge;
				}
			}
			else
			{
				match_assert(THIS_FILE, 814, edge_indices[2]!=NONE);

				bool edge_side = TRIANGLE_EDGE_DESIGNATOR_SIDE(intermediate_edge_designators[2]);
				c_parameterized_edge const *edge = &m_edges[edge_indices[2]];

				candidate->vertex_indices[0] = edge->m_vertex_indices[edge_side ? 0 : 1];
				candidate->vertex_indices[1] = NONE;
				candidate->vertex_indices[2] = edge->m_vertex_indices[edge_side ? 1 : 0];

				c_lightmap_edge const *intermediate_edge = &m_intermediate_geometry->m_edges[TRIANGLE_EDGE_DESIGNATOR_INDEX(intermediate_edge_designators[0])];
				bool intermediate_edge_side = TRIANGLE_EDGE_DESIGNATOR_SIDE(intermediate_edge_designators[0]);

				candidate->new_intermediate_vertex_index = intermediate_edge->m_vertex_indices[intermediate_edge_side ? 0 : 1];
				valid = true;
				candidate->type = _candidate_shares_one_edge;
			}
		}
	}

	if (valid)
	{
		csmemcpy(candidate->edge_indices, edge_indices, sizeof(candidate->edge_indices));
		csmemcpy(candidate->intermediate_edge_designators, intermediate_edge_designators, sizeof(candidate->intermediate_edge_designators));
	}

	return valid;
}

/* Whether the triangle keeps its shape on the texture and is not turned over. */
bool c_parameterized_geometry::candidate_is_valid(s_triangle_candidate *candidate)
{
	bool valid = true;
	real_point2d triangle_vertices[k_vertices_per_triangle_count];

	match_assert(THIS_FILE, 857, candidate);

	if (candidate->vertex_indices[0] == NONE || candidate->vertex_indices[1] == NONE || candidate->vertex_indices[2] == NONE)
	{
		real_vector3d negated_normal;
		long new_vertex_corner = candidate->vertex_indices[0] == NONE ? 0 : (candidate->vertex_indices[1] == NONE ? 1 : 2);

		triangle_vertices[(new_vertex_corner + 1) % k_vertices_per_triangle_count] = m_vertices[candidate->vertex_indices[(new_vertex_corner + 1) % k_vertices_per_triangle_count]].m_point;
		triangle_vertices[(new_vertex_corner + 2) % k_vertices_per_triangle_count] = m_vertices[candidate->vertex_indices[(new_vertex_corner + 2) % k_vertices_per_triangle_count]].m_point;
		negate_vector3d(&m_intermediate_geometry->m_mesh_triangles[candidate->intermediate_triangle_index].m_plane.n, &negated_normal);
		place_third_vertex(&negated_normal, candidate->intermediate_triangle_index, candidate->vertex_indices[(new_vertex_corner + 1) % k_vertices_per_triangle_count], candidate->vertex_indices[(new_vertex_corner + 2) % k_vertices_per_triangle_count], candidate->new_intermediate_vertex_index, &candidate->new_vertex_point);
		triangle_vertices[new_vertex_corner] = candidate->new_vertex_point;
	}
	else
	{
		triangle_vertices[0] = m_vertices[candidate->vertex_indices[0]].m_point;
		triangle_vertices[1] = m_vertices[candidate->vertex_indices[1]].m_point;
		triangle_vertices[2] = m_vertices[candidate->vertex_indices[2]].m_point;
	}

	real const allowed_distortion = k_maximum_edge_distortion;
	real maximum_distortion = 0.0f;

	for (long side_index = 0; side_index < k_vertices_per_triangle_count; side_index++)
	{
		c_lightmap_triangle const *intermediate_triangle = &m_intermediate_geometry->m_triangles[candidate->intermediate_triangle_index];
		long intermediate_edge_index = TRIANGLE_EDGE_DESIGNATOR_INDEX(intermediate_triangle->m_edge_designators[side_index]);
		real scale = m_intermediate_geometry->get_triangle_lightmap_resolution_scale(candidate->intermediate_triangle_index);
		real length = m_intermediate_geometry->m_edges[intermediate_edge_index].m_length * scale;

		if (length > k_minimum_edge_length)
		{
			real distance = distance2d(&triangle_vertices[side_index], &triangle_vertices[(side_index + 1) % k_vertices_per_triangle_count]);

			maximum_distortion = MAX(maximum_distortion, fabs((distance - length) / length));
		}
		else
		{
			/* not used */
			real distance = distance2d(&triangle_vertices[side_index], &triangle_vertices[(side_index + 1) % k_vertices_per_triangle_count]);

			maximum_distortion = MAX(maximum_distortion, allowed_distortion * 100.0f);
		}
	}

	if (maximum_distortion > allowed_distortion)
	{
		valid = false;
	}

	real area;
	real_vector2d a;
	real_vector2d b;

	vector_from_points2d(&triangle_vertices[0], &triangle_vertices[1], &a);
	vector_from_points2d(&triangle_vertices[0], &triangle_vertices[2], &b);
	area = cross_product2d(&b, &a);
	if (area < k_minimum_triangle_area)
	{
		valid = false;
	}

	return valid;
}

/* Two vertices are on the texture: the third lies to their left, as it does on the triangle's plane. */
void c_parameterized_geometry::place_third_vertex(real_vector3d const *normal, long intermediate_triangle_index, long vertex_index0, long vertex_index1, long intermediate_vertex_index, real_point2d *point)
{
	real_matrix4x3 valid_edge_to_world;
	real_matrix4x3 valid_edge_to_pixel_space;
	real_point3d new_point_worldspace = m_intermediate_geometry->m_vertices[intermediate_vertex_index].m_position;
	real_point3d new_point_edge_relative;
	real_point3d new_point_pixel_relative;

	{
		long intermediate_vertex_index0 = m_vertices[vertex_index0].m_intermediate_vertex_index;
		long intermediate_vertex_index1 = m_vertices[vertex_index1].m_intermediate_vertex_index;
		real_point3d vertex0_world = m_intermediate_geometry->m_vertices[intermediate_vertex_index0].m_position;
		real_point3d vertex1_world = m_intermediate_geometry->m_vertices[intermediate_vertex_index1].m_position;
		real_vector3d edge_0_to_1_world;

		vector_from_points3d(&vertex0_world, &vertex1_world, &edge_0_to_1_world);
		normalize3d(&edge_0_to_1_world);
		matrix4x3_from_point_and_vectors(&valid_edge_to_world, &vertex0_world, &edge_0_to_1_world, normal);
	}

	{
		real_point2d vertex0_pixelspace_2d = m_vertices[vertex_index0].m_point;
		real_point2d vertex1_pixelspace_2d = m_vertices[vertex_index1].m_point;
		real_point3d vertex0_pixelspace;
		real_point3d vertex1_pixelspace;
		real_vector3d edge_0_to_1_pixel;

		set_real_point3d(&vertex0_pixelspace, vertex0_pixelspace_2d.x, vertex0_pixelspace_2d.y, 0.0f);
		set_real_point3d(&vertex1_pixelspace, vertex1_pixelspace_2d.x, vertex1_pixelspace_2d.y, 0.0f);
		vector_from_points3d(&vertex0_pixelspace, &vertex1_pixelspace, &edge_0_to_1_pixel);
		normalize3d(&edge_0_to_1_pixel);
		matrix4x3_from_point_and_vectors(&valid_edge_to_pixel_space, &vertex0_pixelspace, &edge_0_to_1_pixel, global_up3d);
	}

	matrix4x3_inverse_transform_point(&valid_edge_to_world, &new_point_worldspace, &new_point_edge_relative);
	new_point_edge_relative.x *= m_intermediate_geometry->get_triangle_lightmap_resolution_scale(intermediate_triangle_index);
	new_point_edge_relative.y *= m_intermediate_geometry->get_triangle_lightmap_resolution_scale(intermediate_triangle_index);
	matrix4x3_transform_point(&valid_edge_to_pixel_space, &new_point_edge_relative, &new_point_pixel_relative);

	point->x = new_point_pixel_relative.x;
	point->y = new_point_pixel_relative.y;
	snap_vertex_point(point);
	separate_vertex_points(&m_vertices[vertex_index0].m_point, &m_vertices[vertex_index1].m_point, point);
}

/* The vertex in which two edges meet, or NONE. */
long c_parameterized_geometry::shared_vertex_index(long edge0_index, long edge1_index)
{
	c_parameterized_edge *edge0;
	c_parameterized_edge *edge1;
	long shared_index = NONE;

	match_assert(THIS_FILE, 1027, edge0_index>=0 && edge0_index<m_edges.size());
	match_assert(THIS_FILE, 1028, edge1_index>=0 && edge1_index<m_edges.size());

	edge0 = &m_edges[edge0_index];
	edge1 = &m_edges[edge1_index];

	if (MAX(edge0->m_vertex_indices[0], edge0->m_vertex_indices[1]) == MAX(edge1->m_vertex_indices[0], edge1->m_vertex_indices[1]))
	{
		shared_index = MAX(edge0->m_vertex_indices[0], edge0->m_vertex_indices[1]);

		match_assert(THIS_FILE, 1036, edge0->other_vertex_index(shared_index) != edge1->other_vertex_index(shared_index));
	}
	else if (MIN(edge0->m_vertex_indices[0], edge0->m_vertex_indices[1]) == MIN(edge1->m_vertex_indices[0], edge1->m_vertex_indices[1]))
	{
		shared_index = MIN(edge0->m_vertex_indices[0], edge0->m_vertex_indices[1]);

		match_assert(THIS_FILE, 1041, edge0->other_vertex_index(shared_index) != edge1->other_vertex_index(shared_index));
	}

	return shared_index;
}

void c_parameterized_geometry::validate()
{
	long triangle_count = m_triangles.size();

	for (long triangle_index = 0; triangle_index < triangle_count; triangle_index++)
	{
		c_parameterized_triangle const *triangle = &m_triangles[triangle_index];

		for (long side_index = 0; side_index < k_vertices_per_triangle_count; side_index++)
		{
			c_parameterized_edge const *edge = &m_edges[triangle->m_edge_indices[side_index]];
			long next_vertex_index = (side_index + 1) % k_vertices_per_triangle_count;

			match_assert(THIS_FILE, 1063, edge->m_triangle_indices[0]==triangle_index || edge->m_triangle_indices[1]==triangle_index);
			match_assert(THIS_FILE, 1064, edge->m_vertex_indices[0]==triangle->m_vertex_indices[side_index] || edge->m_vertex_indices[1]==triangle->m_vertex_indices[side_index]);
			match_assert(THIS_FILE, 1065, edge->m_vertex_indices[0]==triangle->m_vertex_indices[next_vertex_index] || edge->m_vertex_indices[1]==triangle->m_vertex_indices[next_vertex_index]);
		}
	}
}

real c_parameterized_geometry::vertex_distance(long vertex_index0, long vertex_index1)
{
	real distance = REAL_MAX;

	if (vertex_index0 >= 0 && vertex_index0 < m_vertices.size() && vertex_index1 >= 0 && vertex_index1 < m_vertices.size())
	{
		distance = distance2d(&m_vertices[vertex_index0].m_point, &m_vertices[vertex_index1].m_point);
	}

	return distance;
}

void c_parameterized_geometry::get_worldspace_data(long triangle_index, real u, real v, real_point3d *position, real_vector3d *normal, real_vector3d *geometric_normal, real_matrix4x3 const *transform, bool *unrasterized)
{
	match_assert(THIS_FILE, 1105, triangle_index>=0 && triangle_index<m_triangles.size());

	c_parameterized_triangle const *triangle = &m_triangles[triangle_index];
	long intermediate_triangle_index = triangle->m_intermediate_triangle_index;

	match_assert(THIS_FILE, 1108, intermediate_triangle_index>=0 && intermediate_triangle_index<m_intermediate_geometry->m_triangles.size());

	c_lightmap_triangle const *intermediate_triangle = &m_intermediate_geometry->m_triangles[intermediate_triangle_index];
	c_lightmap_mesh_triangle const *mesh_triangle = &m_intermediate_geometry->m_mesh_triangles[intermediate_triangle_index];

	if (mesh_triangle->is_unrasterized())
	{
		*unrasterized = true;
	}
	else
	{
		*unrasterized = false;
		shade_vector3d(
			(real_vector3d const *)&m_intermediate_geometry->m_vertices[mesh_triangle->m_vertex_indices[0]].m_position,
			(real_vector3d const *)&m_intermediate_geometry->m_vertices[mesh_triangle->m_vertex_indices[1]].m_position,
			(real_vector3d const *)&m_intermediate_geometry->m_vertices[mesh_triangle->m_vertex_indices[2]].m_position,
			u,
			v,
			(real_vector3d *)position);
		shade_vector3d(
			&m_intermediate_geometry->m_vertices[mesh_triangle->m_vertex_indices[0]].m_normal,
			&m_intermediate_geometry->m_vertices[mesh_triangle->m_vertex_indices[1]].m_normal,
			&m_intermediate_geometry->m_vertices[mesh_triangle->m_vertex_indices[2]].m_normal,
			u,
			v,
			normal);
		normalize3d(normal);
		*geometric_normal = mesh_triangle->m_plane.n;
		normalize3d(geometric_normal);

		if (transform)
		{
			matrix4x3_transform_point(transform, position, position);
			matrix4x3_transform_normal(transform, normal, normal);
			matrix4x3_transform_normal(transform, geometric_normal, geometric_normal);
		}
	}
}

static void snap_vertex_point(real_point2d *point)
{
	long const positions_per_pixel = k_vertex_positions_per_pixel;
	long x = (long)(point->x * positions_per_pixel);
	long y = (long)(point->y * positions_per_pixel);

	point->x = x / (real)positions_per_pixel;
	point->y = y / (real)positions_per_pixel;
}

/* Moves a point that would be in the same pixel as one of two others to the pixel beside it. */
static void separate_vertex_points(real_point2d const *ref0, real_point2d const *ref1, real_point2d *texcoord)
{
	long point_x = (long)floor(texcoord->x + 0.5f);
	long point_y = (long)floor(texcoord->y + 0.5f);

	match_assert(THIS_FILE, 1174, texcoord);
	match_assert(THIS_FILE, 1175, ref0);

	long ref_x = (long)floor(ref0->x + 0.5f);
	long ref_y = (long)floor(ref0->y + 0.5f);

	if (point_x == ref_x && point_y == ref_y)
	{
		real_vector2d ref0_to_texcoord;

		vector_from_points2d(ref0, texcoord, &ref0_to_texcoord);
		if (fabs(ref0_to_texcoord.i) > fabs(ref0_to_texcoord.j))
		{
			if (ref0_to_texcoord.i > 0.0f)
			{
				texcoord->x = ref_x + 1;
				texcoord->y = ref_y;
			}
			else
			{
				texcoord->x = ref_x - 1;
				texcoord->y = ref_y;
			}
		}
		else
		{
			if (ref0_to_texcoord.j > 0.0f)
			{
				texcoord->x = ref_x;
				texcoord->y = ref_y + 1;
			}
			else
			{
				texcoord->x = ref_x;
				texcoord->y = ref_y - 1;
			}
		}
	}

	if (ref1)
	{
		long ref1_x = (long)floor(ref1->x + 0.5f);
		long ref1_y = (long)floor(ref1->y + 0.5f);

		point_x = (long)floor(texcoord->x + 0.5f);
		point_y = (long)floor(texcoord->y + 0.5f);
		if (point_x == ref1_x && point_y == ref1_y)
		{
			real_vector2d ref0_to_ref1;
			real_vector2d ref0_to_ref1_perp;
			real_vector2d ref0_to_texcoord;

			/* away from the line between the two others, on the side where the point is */
			vector_from_points2d(ref0, ref1, &ref0_to_ref1);
			perpendicular2d(&ref0_to_ref1, &ref0_to_ref1_perp);
			vector_from_points2d(ref0, texcoord, &ref0_to_texcoord);
			if (dot_product2d(&ref0_to_ref1_perp, &ref0_to_texcoord) > 0.0f)
			{
			}
			else
			{
				negate_vector2d(&ref0_to_ref1_perp, &ref0_to_ref1_perp);
			}

			if (fabs(ref0_to_ref1_perp.i) > fabs(ref0_to_ref1_perp.j))
			{
				if (ref0_to_ref1_perp.i > 0.0f)
				{
					texcoord->x = ref1_x + 1;
					texcoord->y = ref1_y;
				}
				else
				{
					texcoord->x = ref1_x - 1;
					texcoord->y = ref1_y;
				}
			}
			else
			{
				if (ref0_to_ref1_perp.j > 0.0f)
				{
					texcoord->x = ref1_x;
					texcoord->y = ref1_y + 1;
				}
				else
				{
					texcoord->x = ref1_x;
					texcoord->y = ref1_y - 1;
				}
			}
		}
	}
}

long c_parameterized_geometry::report_memory_usage(long depth) const
{
	long total_size = 0;
	long base_size = sizeof(*this) + m_intermediate_triangle_triangle_indices.size() * sizeof(long);

	total_size += base_size;

	/* the original adds the size of an element to the number of elements; the author meant to multiply */
	long vertices_size = m_vertices.size() + sizeof(c_parameterized_vertex);
	total_size += vertices_size;
	long edges_size = m_edges.size() + sizeof(c_parameterized_edge);
	total_size += edges_size;
	long triangles_size = m_triangles.size() + sizeof(c_parameterized_triangle);
	total_size += triangles_size;

	lightmap_report_memory_usage("c_lightmap_geometry (TOTAL)", total_size, depth);
	lightmap_report_memory_usage("c_lightmap_geometry (base)", base_size, depth + 1);
	lightmap_report_memory_usage("c_lightmap_geometry (vertices)", vertices_size, depth + 1);
	lightmap_report_memory_usage("c_lightmap_geometry (edges)", edges_size, depth + 1);
	lightmap_report_memory_usage("c_lightmap_geometry (triangles)", triangles_size, depth + 1);

	return total_size;
}
