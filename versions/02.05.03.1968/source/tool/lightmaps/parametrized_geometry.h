#ifndef __PARAMETRIZED_GEOMETRY_H__
#define __PARAMETRIZED_GEOMETRY_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"

#include <vector>

/* ---------- types */

class c_lightmap_intermediate_geometry;
struct s_parametrize_data;
struct s_triangle_candidate;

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
		m_triangle_indices[0] = NONE;
		m_triangle_indices[1] = NONE;
	}

	long other_vertex_index(long vertex_index)
	{
		long other_vertex_index;

		if (m_vertex_indices[0] == vertex_index)
		{
			other_vertex_index = m_vertex_indices[1];
		}
		else
		{
			match_assert("..\\..\\source\\tool\\lightmaps\\parametrized_geometry.h", 57, m_vertex_indices[1]==vertex_index);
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

	void prepare(c_lightmap_intermediate_geometry *intermediate_geometry);
	void parametrize();
	void get_worldspace_data(long triangle_index, real u, real v, real_point3d *position, real_vector3d *normal, real_vector3d *geometric_normal);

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
	void add_edge_to_intermediate_edge(long intermediate_edge_index, long edge_index);

public:
	/* for every edge of the intermediate geometry, the edges it became: more than one where the texture is cut */
	std::vector<std::vector<long> > m_intermediate_edge_edge_indices;

	/* for every triangle of the intermediate geometry, its index in m_triangles */
	std::vector<long> m_intermediate_triangle_triangle_indices;

	std::vector<c_parameterized_vertex> m_vertices;
	std::vector<c_parameterized_edge> m_edges;
	std::vector<c_parameterized_triangle> m_triangles;
	c_lightmap_intermediate_geometry *m_intermediate_geometry;
};

#endif // __PARAMETRIZED_GEOMETRY_H__
