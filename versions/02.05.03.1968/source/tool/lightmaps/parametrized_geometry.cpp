/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/progress.h"
#include "math/real_math.h"
#include "tool/lightmaps/lightmap_intermediate_geometry.h"
#include "tool/lightmaps/lightmaps.h"
#include "tool/lightmaps/parametrized_geometry.h"

#include <queue>

/* ---------- constants */

#define THIS_FILE "lightmaps\\parametrized_geometry.cpp"

/* how much the length of an edge on the texture may differ from its true length */
#define k_maximum_edge_distortion 0.2f
#define k_degenerate_edge_distortion 20.0f

#define k_minimum_triangle_area 0.0001f

/* a triangle this close to horizontal is laid out along the left vector instead of the up vector */
#define k_horizontal_triangle_cosine 0.99f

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
	std::vector<bool> m_triangles_visited;
	std::queue<long> m_triangles_to_visit;
	std::vector<s_triangle_candidate> m_current_candidates;
};

/* ---------- code */

inline void c_parameterized_geometry::add_edge_to_intermediate_edge(long intermediate_edge_index, long edge_index)
{
	m_intermediate_edge_edge_indices[intermediate_edge_index].push_back(edge_index);

	long shared_edge_index = m_intermediate_geometry->m_edges[intermediate_edge_index].m_shared_edge_index;

	if (shared_edge_index != NONE)
	{
		m_intermediate_edge_edge_indices[shared_edge_index].push_back(edge_index);
	}
}

c_parameterized_geometry::c_parameterized_geometry()
{
	m_intermediate_geometry = NULL;
}

void c_parameterized_geometry::prepare(c_lightmap_intermediate_geometry *intermediate_geometry)
{
	m_intermediate_geometry = intermediate_geometry;
	m_intermediate_triangle_triangle_indices.resize(intermediate_geometry->m_triangles.size(), NONE);
	m_intermediate_edge_edge_indices.resize(intermediate_geometry->m_edges.size());
}

void c_parameterized_geometry::parametrize()
{
	s_parametrize_data data;

	match_assert(THIS_FILE, 96, m_intermediate_geometry);
	match_assert(THIS_FILE, 97, m_intermediate_geometry->m_triangles.size()>0);

	progress_new("parametrizing geometry");
	data.m_triangles_visited.resize(m_intermediate_geometry->m_triangles.size(), false);

	long next_unvisited_triangle_index = next_unvisited_triangle(&data);

	while (next_unvisited_triangle_index != NONE)
	{
		std::vector<long> marked_but_not_added;

		match_assert(THIS_FILE, 108, data.m_triangles_to_visit.empty());

		data.m_triangles_to_visit.push(next_unvisited_triangle_index);
		data.m_triangles_visited[next_unvisited_triangle_index] = true;

		while (!data.m_triangles_to_visit.empty())
		{
			next_unvisited_triangle_index = data.m_triangles_to_visit.front();
			data.m_triangles_to_visit.pop();

			data.m_current_candidates.clear();
			find_candidates(&data, next_unvisited_triangle_index);

			if (data.m_current_candidates.empty())
			{
				if (data.m_triangles_to_visit.empty())
				{
					place_initial_triangle(next_unvisited_triangle_index);
					append_neighbors(&data, next_unvisited_triangle_index);
				}
				else
				{
					/* it does not fit onto its neighbors: another chart can begin with it */
					marked_but_not_added.push_back(next_unvisited_triangle_index);
				}
			}
			else
			{
				apply_candidate(&data.m_current_candidates[0]);
				append_neighbors(&data, next_unvisited_triangle_index);
			}

			validate();
		}

		long unplaced_triangle_count = marked_but_not_added.size();

		for (long unplaced_triangle_index = 0; unplaced_triangle_index < unplaced_triangle_count; unplaced_triangle_index++)
		{
			data.m_triangles_visited[marked_but_not_added[unplaced_triangle_index]] = false;
		}

		next_unvisited_triangle_index = next_unvisited_triangle(&data);
	}

	append_invalid_triangles(&data);
	progress_done();

	match_assert(THIS_FILE, 180, m_triangles.size() == m_intermediate_geometry->m_triangles.size());
}

void c_parameterized_geometry::place_initial_triangle(long intermediate_triangle_index)
{
	c_lightmap_intermediate_triangle const *intermediate_triangle = &m_intermediate_geometry->m_triangles[intermediate_triangle_index];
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
	long vertex_indices[k_vertices_per_triangle_count];
	long edge_indices[k_vertices_per_triangle_count];

	{
		c_parameterized_vertex vertex;

		vertex.m_intermediate_vertex_index = intermediate_triangle->m_vertex_indices[0];
		vertex.m_point = *global_origin2d;
		vertex_indices[0] = m_vertices.size();
		m_vertices.push_back(vertex);

		vertex.m_intermediate_vertex_index = intermediate_triangle->m_vertex_indices[1];
		place_second_vertex(intermediate_triangle_index, &vertex.m_point);
		vertex_indices[1] = m_vertices.size();
		m_vertices.push_back(vertex);
	}

	{
		c_parameterized_edge edge;

		edge.m_vertex_indices[0] = edges_flipped[0] ? vertex_indices[1] : vertex_indices[0];
		edge.m_vertex_indices[1] = edges_flipped[0] ? vertex_indices[0] : vertex_indices[1];
		edge.m_intermediate_edge_index = intermediate_edge_indices[0];
		edge.m_length = vertex_distance(vertex_indices[0], vertex_indices[1]);
		edge_indices[0] = m_edges.size();
		m_edges.push_back(edge);
		add_edge_to_intermediate_edge(intermediate_edge_indices[0], edge_indices[0]);
	}

	{
		long intermediate_vertex_index = intermediate_triangle->m_vertex_indices[2];
		c_parameterized_vertex vertex;

		place_third_vertex(&m_intermediate_geometry->m_triangles[intermediate_triangle_index].m_plane.n, intermediate_triangle_index, vertex_indices[0], vertex_indices[1], intermediate_vertex_index, &vertex.m_point);
		vertex.m_intermediate_vertex_index = intermediate_vertex_index;
		vertex_indices[2] = m_vertices.size();
		m_vertices.push_back(vertex);
	}

	{
		c_parameterized_edge edge;

		edge.m_vertex_indices[0] = edges_flipped[1] ? vertex_indices[2] : vertex_indices[1];
		edge.m_vertex_indices[1] = edges_flipped[1] ? vertex_indices[1] : vertex_indices[2];
		edge.m_intermediate_edge_index = intermediate_edge_indices[1];
		edge.m_length = vertex_distance(vertex_indices[1], vertex_indices[2]);
		edge_indices[1] = m_edges.size();
		m_edges.push_back(edge);
		add_edge_to_intermediate_edge(intermediate_edge_indices[1], edge_indices[1]);
	}

	{
		c_parameterized_edge edge;

		edge.m_vertex_indices[0] = edges_flipped[2] ? vertex_indices[0] : vertex_indices[2];
		edge.m_vertex_indices[1] = edges_flipped[2] ? vertex_indices[2] : vertex_indices[0];
		edge.m_intermediate_edge_index = intermediate_edge_indices[2];
		edge.m_length = vertex_distance(vertex_indices[2], vertex_indices[0]);
		edge_indices[2] = m_edges.size();
		m_edges.push_back(edge);
		add_edge_to_intermediate_edge(intermediate_edge_indices[2], edge_indices[2]);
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

void c_parameterized_geometry::apply_candidate(s_triangle_candidate *candidate)
{
	match_assert(THIS_FILE, 393, candidate);

	if (candidate)
	{
		c_lightmap_intermediate_triangle const *intermediate_triangle = &m_intermediate_geometry->m_triangles[candidate->intermediate_triangle_index];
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

		if (candidate->type == _candidate_shares_one_edge)
		{
			long new_vertex_corner = candidate->vertex_indices[0] == NONE ? 0 : (candidate->vertex_indices[1] == NONE ? 1 : 2);

			match_assert(THIS_FILE, 423, candidate->vertex_indices[new_vertex_corner]==NONE);
			match_assert(THIS_FILE, 424, candidate->new_intermediate_vertex_index!=NONE);

			c_parameterized_vertex new_vertex;

			new_vertex.m_intermediate_vertex_index = candidate->new_intermediate_vertex_index;
			new_vertex.m_point = candidate->new_vertex_point;

			long vertex_index = m_vertices.size();

			m_vertices.push_back(new_vertex);
			candidate->vertex_indices[new_vertex_corner] = vertex_index;
		}

		match_assert(THIS_FILE, 435, candidate->vertex_indices[0]!=NONE && candidate->vertex_indices[1]!=NONE && candidate->vertex_indices[2]!=NONE);

		for (long side_index = 0; side_index < k_vertices_per_triangle_count; side_index++)
		{
			if (candidate->edge_indices[side_index] == NONE)
			{
				c_parameterized_edge new_edge;
				long vertex_index0 = candidate->vertex_indices[side_index];
				long vertex_index1 = candidate->vertex_indices[(side_index + 1) % k_vertices_per_triangle_count];

				new_edge.m_intermediate_edge_index = intermediate_edge_indices[side_index];
				new_edge.m_vertex_indices[0] = edges_flipped[side_index] ? vertex_index1 : vertex_index0;
				new_edge.m_vertex_indices[1] = edges_flipped[side_index] ? vertex_index0 : vertex_index1;
				new_edge.m_length = vertex_distance(vertex_index0, vertex_index1);

				long edge_index = m_edges.size();

				m_edges.push_back(new_edge);
				candidate->edge_indices[side_index] = edge_index;
				add_edge_to_intermediate_edge(intermediate_edge_indices[side_index], edge_index);
			}
		}

		match_assert(THIS_FILE, 460, candidate->edge_indices[0]!=NONE && candidate->edge_indices[1]!=NONE && candidate->edge_indices[2]!=NONE);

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

		match_assert(THIS_FILE, 481, m_edges[candidate->edge_indices[0]].m_triangle_indices[edge_triangle_sides[0]]==NONE);
		m_edges[candidate->edge_indices[0]].m_triangle_indices[edge_triangle_sides[0]] = triangle_index;
		match_assert(THIS_FILE, 483, m_edges[candidate->edge_indices[1]].m_triangle_indices[edge_triangle_sides[1]]==NONE);
		m_edges[candidate->edge_indices[1]].m_triangle_indices[edge_triangle_sides[1]] = triangle_index;
		match_assert(THIS_FILE, 485, m_edges[candidate->edge_indices[2]].m_triangle_indices[edge_triangle_sides[2]]==NONE);
		m_edges[candidate->edge_indices[2]].m_triangle_indices[edge_triangle_sides[2]] = triangle_index;
	}
}

void c_parameterized_geometry::append_invalid_triangles(s_parametrize_data *data)
{
	long intermediate_triangle_count = m_intermediate_geometry->m_triangles.size();

	for (long intermediate_triangle_index = 0; intermediate_triangle_index < intermediate_triangle_count; intermediate_triangle_index++)
	{
		if (!data->m_triangles_visited[intermediate_triangle_index] && !m_intermediate_geometry->m_triangles[intermediate_triangle_index].m_valid)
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
	c_lightmap_intermediate_triangle const *intermediate_triangle = &m_intermediate_geometry->m_triangles[intermediate_triangle_index];

	for (long side_index = 0; side_index < k_vertices_per_triangle_count; side_index++)
	{
		long edge_designator = intermediate_triangle->m_edge_designators[side_index];

		match_assert(THIS_FILE, 580, edge_designator!=NONE);

		long other_triangle_index = m_intermediate_geometry->other_triangle_index_from_edge(TRIANGLE_EDGE_DESIGNATOR_INDEX(edge_designator), intermediate_triangle_index, TRIANGLE_EDGE_DESIGNATOR_SIDE(edge_designator));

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
	match_assert(THIS_FILE, 603, intermediate_triangle_index!=NONE);
	match_assert(THIS_FILE, 604, data->m_current_candidates.empty());

	if (intermediate_triangle_index != NONE)
	{
		c_lightmap_intermediate_triangle const *intermediate_triangle = &m_intermediate_geometry->m_triangles[intermediate_triangle_index];
		long intermediate_edge_designators[k_vertices_per_triangle_count];

		intermediate_edge_designators[0] = intermediate_triangle->m_edge_designators[0];
		intermediate_edge_designators[1] = intermediate_triangle->m_edge_designators[1];
		intermediate_edge_designators[2] = intermediate_triangle->m_edge_designators[2];

		std::vector<long> const &edge0_indices = m_intermediate_edge_edge_indices[TRIANGLE_EDGE_DESIGNATOR_INDEX(intermediate_edge_designators[0])];
		std::vector<long> const &edge1_indices = m_intermediate_edge_edge_indices[TRIANGLE_EDGE_DESIGNATOR_INDEX(intermediate_edge_designators[1])];
		std::vector<long> const &edge2_indices = m_intermediate_edge_edge_indices[TRIANGLE_EDGE_DESIGNATOR_INDEX(intermediate_edge_designators[2])];
		long edge0_count = edge0_indices.size();
		long edge1_count = edge1_indices.size();
		long edge2_count = edge2_indices.size();

		for (long i = 0; i <= edge0_count; i++)
		{
			long edge_indices[k_vertices_per_triangle_count];

			edge_indices[0] = i == edge0_count ? NONE : edge0_indices[i];

			for (long j = 0; j <= edge1_count; j++)
			{
				edge_indices[1] = j == edge1_count ? NONE : edge1_indices[j];

				for (long k = 0; k <= edge2_count; k++)
				{
					s_triangle_candidate candidate;

					edge_indices[2] = k == edge2_count ? NONE : edge2_indices[k];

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

	match_assert(THIS_FILE, 664, edge_indices);
	match_assert(THIS_FILE, 665, intermediate_edge_designators);
	match_assert(THIS_FILE, 666, candidate);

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
						candidate->type = _candidate_shares_three_edges;
						valid = true;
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
						candidate->type = _candidate_shares_two_edges;
						valid = true;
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
						candidate->type = _candidate_shares_two_edges;
						valid = true;
					}
				}
				else
				{
					bool edge_side = TRIANGLE_EDGE_DESIGNATOR_SIDE(intermediate_edge_designators[0]);
					c_parameterized_edge const *edge = &m_edges[edge_indices[0]];

					candidate->vertex_indices[0] = edge->m_vertex_indices[edge_side ? 1 : 0];
					candidate->vertex_indices[1] = edge->m_vertex_indices[edge_side ? 0 : 1];
					candidate->vertex_indices[2] = NONE;
					candidate->new_intermediate_vertex_index = m_intermediate_geometry->m_edges[TRIANGLE_EDGE_DESIGNATOR_INDEX(intermediate_edge_designators[1])].m_vertex_indices[TRIANGLE_EDGE_DESIGNATOR_SIDE(intermediate_edge_designators[1]) ? 0 : 1];
					candidate->type = _candidate_shares_one_edge;
					valid = true;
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
						candidate->type = _candidate_shares_two_edges;
						valid = true;
					}
				}
				else
				{
					bool edge_side = TRIANGLE_EDGE_DESIGNATOR_SIDE(intermediate_edge_designators[1]);
					c_parameterized_edge const *edge = &m_edges[edge_indices[1]];

					candidate->vertex_indices[0] = NONE;
					candidate->vertex_indices[1] = edge->m_vertex_indices[edge_side ? 1 : 0];
					candidate->vertex_indices[2] = edge->m_vertex_indices[edge_side ? 0 : 1];
					candidate->new_intermediate_vertex_index = m_intermediate_geometry->m_edges[TRIANGLE_EDGE_DESIGNATOR_INDEX(intermediate_edge_designators[2])].m_vertex_indices[TRIANGLE_EDGE_DESIGNATOR_SIDE(intermediate_edge_designators[2]) ? 0 : 1];
					candidate->type = _candidate_shares_one_edge;
					valid = true;
				}
			}
			else
			{
				match_assert(THIS_FILE, 797, edge_indices[2]!=NONE);

				bool edge_side = TRIANGLE_EDGE_DESIGNATOR_SIDE(intermediate_edge_designators[2]);
				c_parameterized_edge const *edge = &m_edges[edge_indices[2]];

				candidate->vertex_indices[0] = edge->m_vertex_indices[edge_side ? 0 : 1];
				candidate->vertex_indices[1] = NONE;
				candidate->vertex_indices[2] = edge->m_vertex_indices[edge_side ? 1 : 0];
				candidate->new_intermediate_vertex_index = m_intermediate_geometry->m_edges[TRIANGLE_EDGE_DESIGNATOR_INDEX(intermediate_edge_designators[0])].m_vertex_indices[TRIANGLE_EDGE_DESIGNATOR_SIDE(intermediate_edge_designators[0]) ? 0 : 1];
				candidate->type = _candidate_shares_one_edge;
				valid = true;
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

	match_assert(THIS_FILE, 840, candidate);

	if (candidate->vertex_indices[0] != NONE && candidate->vertex_indices[1] != NONE && candidate->vertex_indices[2] != NONE)
	{
		triangle_vertices[0] = m_vertices[candidate->vertex_indices[0]].m_point;
		triangle_vertices[1] = m_vertices[candidate->vertex_indices[1]].m_point;
		triangle_vertices[2] = m_vertices[candidate->vertex_indices[2]].m_point;
	}
	else
	{
		long new_vertex_corner = candidate->vertex_indices[0] == NONE ? 0 : (candidate->vertex_indices[1] == NONE ? 1 : 2);
		long corner0 = (new_vertex_corner + 1) % k_vertices_per_triangle_count;
		long vertex_index0 = candidate->vertex_indices[corner0];

		triangle_vertices[corner0] = m_vertices[vertex_index0].m_point;

		long corner1 = (new_vertex_corner + 2) % k_vertices_per_triangle_count;
		long vertex_index1 = candidate->vertex_indices[corner1];

		triangle_vertices[corner1] = m_vertices[vertex_index1].m_point;
		place_third_vertex(&m_intermediate_geometry->m_triangles[candidate->intermediate_triangle_index].m_plane.n, candidate->intermediate_triangle_index, vertex_index0, vertex_index1, candidate->new_intermediate_vertex_index, &candidate->new_vertex_point);
		triangle_vertices[new_vertex_corner] = candidate->new_vertex_point;
	}

	real maximum_distortion = 0.0f;

	for (long side_index = 0; side_index < k_vertices_per_triangle_count; side_index++)
	{
		long intermediate_edge_index = TRIANGLE_EDGE_DESIGNATOR_INDEX(m_intermediate_geometry->m_triangles[candidate->intermediate_triangle_index].m_edge_designators[side_index]);
		real scale = m_intermediate_geometry->get_triangle_lightmap_scale(candidate->intermediate_triangle_index) * global_lightmap_control.luminels_per_world_unit;
		real length = scale * m_intermediate_geometry->m_edges[intermediate_edge_index].m_length;

		if (length > 0.0f)
		{
			double distortion = fabs((distance2d(&triangle_vertices[side_index], &triangle_vertices[(side_index + 1) % k_vertices_per_triangle_count]) - length) / length);

			maximum_distortion = MAX(maximum_distortion, distortion);
		}
		else
		{
			maximum_distortion = MAX(maximum_distortion, k_degenerate_edge_distortion);
		}
	}

	if (maximum_distortion > k_maximum_edge_distortion)
	{
		valid = false;
	}

	real_vector2d a;
	real_vector2d b;

	vector_from_points2d(&triangle_vertices[0], &triangle_vertices[1], &a);
	vector_from_points2d(&triangle_vertices[0], &triangle_vertices[2], &b);

	if (cross_product2d(&b, &a) < k_minimum_triangle_area)
	{
		valid = false;
	}

	return valid;
}

/* The first vertex is at the origin. */
void c_parameterized_geometry::place_second_vertex(long intermediate_triangle_index, real_point2d *point)
{
	c_lightmap_intermediate_triangle const *intermediate_triangle = &m_intermediate_geometry->m_triangles[intermediate_triangle_index];
	real_plane3d axis_plane;
	real_point3d intersection_point;
	real_vector3d intersection_vector;
	real length = m_intermediate_geometry->get_triangle_lightmap_scale(intermediate_triangle_index) * distance3d(&m_intermediate_geometry->m_vertices[intermediate_triangle->m_vertex_indices[0]].m_position, &m_intermediate_geometry->m_vertices[intermediate_triangle->m_vertex_indices[1]].m_position) * global_lightmap_control.luminels_per_world_unit;

	if (fabs(dot_product3d(&intermediate_triangle->m_plane.n, global_up3d)) > k_horizontal_triangle_cosine)
	{
		plane3d_from_point_and_normal(&axis_plane, &m_intermediate_geometry->m_vertices[intermediate_triangle->m_vertex_indices[0]].m_position, global_left3d);
	}
	else
	{
		plane3d_from_point_and_normal(&axis_plane, &m_intermediate_geometry->m_vertices[intermediate_triangle->m_vertex_indices[0]].m_position, global_up3d);
	}

	if (line_from_planes3d(&intermediate_triangle->m_plane, &axis_plane, &intersection_point, &intersection_vector))
	{
		real_matrix4x3 texture_space_to_world_space;
		real_vector3d transformed_point;

		normalize3d(&intersection_vector);
		matrix4x3_from_point_and_vectors(&texture_space_to_world_space, &m_intermediate_geometry->m_vertices[intermediate_triangle->m_vertex_indices[0]].m_position, &intersection_vector, &intermediate_triangle->m_plane.n);
		matrix4x3_inverse_transform_point(&texture_space_to_world_space, &m_intermediate_geometry->m_vertices[intermediate_triangle->m_vertex_indices[1]].m_position, (real_point3d *)&transformed_point);
		normalize3d(&transformed_point);
		scale_vector3d(&transformed_point, length, &transformed_point);
		set_real_point2d(point, transformed_point.i, transformed_point.j);
	}
	else
	{
		set_real_point2d(point, 0.0f, length);
	}
}

long c_parameterized_geometry::next_unvisited_triangle(s_parametrize_data *data)
{
	long intermediate_triangle_count = m_intermediate_geometry->m_triangles.size();
	long intermediate_triangle_index;

	for (intermediate_triangle_index = 0; intermediate_triangle_index < intermediate_triangle_count; intermediate_triangle_index++)
	{
		if (!data->m_triangles_visited[intermediate_triangle_index])
		{
			break;
		}
	}

	progress_update(intermediate_triangle_index, intermediate_triangle_count);

	return intermediate_triangle_index == intermediate_triangle_count ? NONE : intermediate_triangle_index;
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
		real_vector3d edge_0_to_1_pixel;

		vector_from_points3d(&vertex0_world, &vertex1_world, &edge_0_to_1_pixel);
		normalize3d(&edge_0_to_1_pixel);
		matrix4x3_from_point_and_vectors(&valid_edge_to_world, &vertex0_world, &edge_0_to_1_pixel, normal);
	}

	{
		real_point2d vertex0_pixelspace_2d = m_vertices[vertex_index0].m_point;
		real_point2d vertex1_pixelspace_2d = m_vertices[vertex_index1].m_point;
		real_point3d vertex0_pixelspace;
		real_vector3d edge_0_to_1_pixel;

		set_real_point3d(&vertex0_pixelspace, vertex0_pixelspace_2d.x, vertex0_pixelspace_2d.y, 0.0f);
		set_real_vector3d(&edge_0_to_1_pixel, vertex1_pixelspace_2d.x - vertex0_pixelspace_2d.x, vertex1_pixelspace_2d.y - vertex0_pixelspace_2d.y, 0.0f);
		normalize3d(&edge_0_to_1_pixel);
		matrix4x3_from_point_and_vectors(&valid_edge_to_pixel_space, &vertex0_pixelspace, &edge_0_to_1_pixel, global_up3d);
	}

	matrix4x3_inverse_transform_point(&valid_edge_to_world, &new_point_worldspace, &new_point_edge_relative);
	new_point_edge_relative.x *= m_intermediate_geometry->get_triangle_lightmap_scale(intermediate_triangle_index) * global_lightmap_control.luminels_per_world_unit;
	new_point_edge_relative.y *= m_intermediate_geometry->get_triangle_lightmap_scale(intermediate_triangle_index) * global_lightmap_control.luminels_per_world_unit;
	matrix4x3_transform_point(&valid_edge_to_pixel_space, &new_point_edge_relative, &new_point_pixel_relative);

	point->x = new_point_pixel_relative.x;
	point->y = new_point_pixel_relative.y;
}

/* The vertex in which two edges meet, or NONE. */
long c_parameterized_geometry::shared_vertex_index(long edge0_index, long edge1_index)
{
	long shared_index = NONE;

	match_assert(THIS_FILE, 1004, edge0_index>=0 && edge0_index<m_edges.size());
	match_assert(THIS_FILE, 1005, edge1_index>=0 && edge1_index<m_edges.size());

	c_parameterized_edge *edge0 = &m_edges[edge0_index];
	c_parameterized_edge *edge1 = &m_edges[edge1_index];

	if (MAX(edge0->m_vertex_indices[0], edge0->m_vertex_indices[1]) == MAX(edge1->m_vertex_indices[0], edge1->m_vertex_indices[1]))
	{
		shared_index = MAX(edge0->m_vertex_indices[0], edge0->m_vertex_indices[1]);

		match_assert(THIS_FILE, 1013, edge0->other_vertex_index(shared_index) != edge1->other_vertex_index(shared_index));
	}
	else if (MIN(edge0->m_vertex_indices[0], edge0->m_vertex_indices[1]) == MIN(edge1->m_vertex_indices[0], edge1->m_vertex_indices[1]))
	{
		shared_index = MIN(edge0->m_vertex_indices[0], edge0->m_vertex_indices[1]);

		match_assert(THIS_FILE, 1018, edge0->other_vertex_index(shared_index) != edge1->other_vertex_index(shared_index));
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

			match_assert(THIS_FILE, 1040, edge->m_triangle_indices[0]==triangle_index || edge->m_triangle_indices[1]==triangle_index);
			match_assert(THIS_FILE, 1041, edge->m_vertex_indices[0]==triangle->m_vertex_indices[side_index] || edge->m_vertex_indices[1]==triangle->m_vertex_indices[side_index]);
			match_assert(THIS_FILE, 1042, edge->m_vertex_indices[0]==triangle->m_vertex_indices[next_vertex_index] || edge->m_vertex_indices[1]==triangle->m_vertex_indices[next_vertex_index]);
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

void c_parameterized_geometry::get_worldspace_data(long triangle_index, real u, real v, real_point3d *position, real_vector3d *normal, real_vector3d *geometric_normal)
{
	match_assert(THIS_FILE, 1078, triangle_index>=0 && triangle_index<m_triangles.size());

	long intermediate_triangle_index = m_triangles[triangle_index].m_intermediate_triangle_index;
	match_assert(THIS_FILE, 1081, intermediate_triangle_index>=0 && intermediate_triangle_index<m_intermediate_geometry->m_triangles.size());

	c_lightmap_intermediate_triangle const *intermediate_triangle = &m_intermediate_geometry->m_triangles[intermediate_triangle_index];

	shade_vector3d(
		(real_vector3d const *)&m_intermediate_geometry->m_vertices[intermediate_triangle->m_vertex_indices[0]].m_position,
		(real_vector3d const *)&m_intermediate_geometry->m_vertices[intermediate_triangle->m_vertex_indices[1]].m_position,
		(real_vector3d const *)&m_intermediate_geometry->m_vertices[intermediate_triangle->m_vertex_indices[2]].m_position,
		u,
		v,
		(real_vector3d *)position);
	shade_vector3d(
		&m_intermediate_geometry->m_vertices[intermediate_triangle->m_vertex_indices[0]].m_normal,
		&m_intermediate_geometry->m_vertices[intermediate_triangle->m_vertex_indices[1]].m_normal,
		&m_intermediate_geometry->m_vertices[intermediate_triangle->m_vertex_indices[2]].m_normal,
		u,
		v,
		normal);
	normalize3d(normal);
	negate_vector3d(&intermediate_triangle->m_plane.n, geometric_normal);
	normalize3d(geometric_normal);
}
