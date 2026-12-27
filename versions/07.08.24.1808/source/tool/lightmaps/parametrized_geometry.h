#ifndef __PARAMETRIZED_GEOMETRY_H__
#define __PARAMETRIZED_GEOMETRY_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "tool/lightmaps/lightmap_memory.h"

/* ---------- types */

class c_lightmap_geometry;
struct s_parametrize_data;
struct s_triangle_candidate;

/* ---------- constants */

enum
{
	/* how often an edge of the intermediate geometry can be on the texture: once for the triangle on each side */
	k_maximum_edges_per_intermediate_edge = 2
};

/* ---------- classes */

/* A vertex of the intermediate geometry on the plane of the texture. */
class c_parameterized_vertex
{
public:
	long m_intermediate_vertex_index;
	real_point2d m_point;
};

class c_parameterized_edge
{
public:
	c_parameterized_edge()
	{
		m_vertex_indices[0] = NONE;
		m_vertex_indices[1] = NONE;
		m_triangle_indices[0] = NONE;
		m_triangle_indices[1] = NONE;
		m_intermediate_edge_index = NONE;
		m_length = 0.0f;
	}

	long other_vertex_index(long vertex_index)
	{
		long other_vertex_index = NONE;

		if (m_vertex_indices[0] == vertex_index)
		{
			other_vertex_index = m_vertex_indices[1];
		}
		else
		{
			match_assert("e:\\h2v\\main\\source\\h2tool\\lightmaps\\parametrized_geometry.h", 58, m_vertex_indices[1]==vertex_index);
			other_vertex_index = m_vertex_indices[0];
		}

		return other_vertex_index;
	}

	long m_intermediate_edge_index;
	long m_vertex_indices[2];
	long m_triangle_indices[2];
	real m_length;
};

class c_parameterized_triangle
{
public:
	long m_intermediate_triangle_index;
	long m_vertex_indices[3];
	long m_edge_indices[3];

	/* false if the intermediate triangle has no place on the texture */
	bool m_valid;
};

/* The triangles of an intermediate geometry, unfolded onto the plane of the texture with as little distortion as possible. */
class c_parameterized_geometry
{
public:
	c_parameterized_geometry();

	void prepare(c_lightmap_geometry *intermediate_geometry);
	void parametrize();
	void get_worldspace_data(long triangle_index, real u, real v, real_point3d *position, real_vector3d *normal, real_vector3d *geometric_normal, real_matrix4x3 const *transform, bool *unrasterized);
	long report_memory_usage(long depth) const;

private:
	void place_initial_triangle(long intermediate_triangle_index);
	void apply_candidate(s_triangle_candidate *candidate);
	void append_invalid_triangles(s_parametrize_data *data);
	void append_neighbors(s_parametrize_data *data, long intermediate_triangle_index);
	void find_candidates(s_parametrize_data *data, long intermediate_triangle_index);
	bool permutation_is_valid(long *edge_indices, long *intermediate_edge_designators, s_triangle_candidate *candidate);
	bool candidate_is_valid(s_triangle_candidate *candidate);
	void place_second_vertex(long intermediate_triangle_index, real_point2d *point);
	void place_third_vertex(real_vector3d const *normal, long intermediate_triangle_index, long vertex_index0, long vertex_index1, long intermediate_vertex_index, real_point2d *point);
	long next_unvisited_triangle(s_parametrize_data *data);
	long shared_vertex_index(long edge0_index, long edge1_index);
	void validate();
	real vertex_distance(long vertex_index0, long vertex_index1);
	void add_edge_to_intermediate_edge(long edge_index, long intermediate_edge_index);
	long choose_candidate(s_parametrize_data const *data);

public:
	c_parameterized_vertex *get_vertex(long vertex_index)
	{
		return &m_vertices[vertex_index];
	}

	c_parameterized_vertex const *get_vertex(long vertex_index) const
	{
		return &m_vertices[vertex_index];
	}

	c_parameterized_edge *get_edge(long edge_index)
	{
		c_lightmap_block_array<c_parameterized_edge> &edges = m_edges;

		return &edges[edge_index];
	}

	c_parameterized_edge const *get_edge(long edge_index) const
	{
		return &m_edges[edge_index];
	}

	c_parameterized_triangle *get_triangle(long triangle_index)
	{
		c_lightmap_block_array<c_parameterized_triangle> &triangles = m_triangles;

		return &triangles[triangle_index];
	}

	c_parameterized_triangle const *get_triangle(long triangle_index) const
	{
		return &m_triangles[triangle_index];
	}

	/* for every edge of the intermediate geometry, the edges it became: more than one where the texture is cut */
	c_lightmap_block_array<c_lightmap_static_array<long, k_maximum_edges_per_intermediate_edge> > m_intermediate_edge_edge_indices;

	/* for every triangle of the intermediate geometry, its index in m_triangles */
	std::vector<long, c_lightmap_allocator<long > > m_intermediate_triangle_triangle_indices;

	c_lightmap_block_array<c_parameterized_vertex> m_vertices;
	c_lightmap_block_array<c_parameterized_edge> m_edges;
	c_lightmap_block_array<c_parameterized_triangle> m_triangles;
	c_lightmap_geometry *m_intermediate_geometry;
};

#endif // __PARAMETRIZED_GEOMETRY_H__
