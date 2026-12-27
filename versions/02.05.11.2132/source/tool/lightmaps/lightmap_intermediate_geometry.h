#ifndef __LIGHTMAP_INTERMEDIATE_GEOMETRY_H__
#define __LIGHTMAP_INTERMEDIATE_GEOMETRY_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"
#include "tag_files/tag_groups.h"

#include <vector>

/* ---------- constants */

enum
{
	k_vertices_per_triangle_count = 3,
	k_edges_per_triangle_count = 3,
	k_vertices_per_edge_count = 2,
	k_sides_per_edge_count = 2,
	k_maximum_triangles_per_edge = 8
};

/* ---------- macros */

/* An edge knows the triangle on each of its two sides: the triangle's index, which of the triangle's sides the edge is, and the edge's side. */
#define EDGE_TRIANGLE_DESIGNATOR_BUILD(triangle_index, triangle_side, edge_side) (((edge_side) ? FLAG(31) : 0) | (((triangle_side) & 3) << 29) | ((triangle_index) & 0x1FFFFFFF))
#define EDGE_TRIANGLE_DESIGNATOR_INDEX(designator) ((designator) & 0x1FFFFFFF)
#define EDGE_TRIANGLE_DESIGNATOR_TRIANGLE_SIDE(designator) (((designator) >> 29) & 3)
#define EDGE_TRIANGLE_DESIGNATOR_EDGE_SIDE(designator) (TEST_FLAG(designator, 31))

/* A triangle knows its three edges: the edge's index and the side of the edge the triangle is on. */
#define TRIANGLE_EDGE_DESIGNATOR_BUILD(edge_index, edge_side) (((edge_side) ? FLAG(31) : 0) | ((edge_index) & 0x7FFFFFFF))
#define TRIANGLE_EDGE_DESIGNATOR_INDEX(designator) ((designator) & 0x7FFFFFFF)
#define TRIANGLE_EDGE_DESIGNATOR_SIDE(designator) (TEST_FLAG(designator, 31))

/* ---------- types */

struct geometry_section;
struct s_add_part_data;

/* ---------- classes */

class c_lightmap_intermediate_vertex
{
public:
	long m_section_index;
	long m_material_index;
	long m_part_index;
	long m_section_vertex_index;
	real_point3d m_position;
	real_vector3d m_normal;
	real_point2d m_texcoord;
};

class c_lightmap_intermediate_edge
{
public:
	c_lightmap_intermediate_edge(long vertex_index0, long vertex_index1)
	{
		m_vertex_indices[0] = MIN(vertex_index0, vertex_index1);
		m_vertex_indices[1] = MAX(vertex_index0, vertex_index1);
		m_triangle_designators[0] = NONE;
		m_triangle_designators[1] = NONE;
		m_shared_edge_index = NONE;
		m_triangle_index_count = 0;
		for (long triangle_num = 0; triangle_num < k_maximum_triangles_per_edge; triangle_num++)
		{
			m_triangle_indices[triangle_num] = NONE;
		}
	}

	void add_triangle_index(long triangle_index)
	{
		if (m_triangle_index_count < k_maximum_triangles_per_edge)
		{
			m_triangle_indices[m_triangle_index_count++] = triangle_index;
		}
		else
		{
			match_vassert("c:\\prophets\\source\\tool\\lightmaps\\lightmap_intermediate_geometry.h", 103, false, ">8 triangles meeting at one edge?  can't eat that much cock.");
		}
	}

	long remove_triangle_num(long triangle_num)
	{
		match_assert("c:\\prophets\\source\\tool\\lightmaps\\lightmap_intermediate_geometry.h", 111, triangle_num>=0 && triangle_num<m_triangle_index_count);
		match_assert("c:\\prophets\\source\\tool\\lightmaps\\lightmap_intermediate_geometry.h", 112, m_triangle_index_count>0);

		long triangle_index = m_triangle_indices[triangle_num];
		m_triangle_indices[triangle_num] = m_triangle_indices[--m_triangle_index_count];

		return triangle_index;
	}

	void add_triangle_designator(long triangle_index, long triangle_side, bool edge_side)
	{
		long triangle_designator = EDGE_TRIANGLE_DESIGNATOR_BUILD(triangle_index, triangle_side, edge_side);
		long destination_side = edge_side ? 1 : 0;

		match_assert("c:\\prophets\\source\\tool\\lightmaps\\lightmap_intermediate_geometry.h", 128, m_triangle_designators[destination_side]==NONE);
		m_triangle_designators[destination_side] = triangle_designator;
	}

	long m_vertex_indices[k_vertices_per_edge_count];
	long m_triangle_indices[k_maximum_triangles_per_edge];
	long m_triangle_designators[k_sides_per_edge_count];
	long m_triangle_index_count;
	long m_shared_edge_index;
	real m_length;
};

class c_lightmap_intermediate_triangle
{
public:
	c_lightmap_intermediate_triangle(void)
	{
		m_edge_indices[0] = NONE;
		m_edge_indices[1] = NONE;
		m_edge_indices[2] = NONE;
		m_edge_designators[0] = NONE;
		m_edge_designators[1] = NONE;
		m_edge_designators[2] = NONE;
		m_valid = true;
	}

	void replace_edge_index(long old_edge_index, long new_edge_index)
	{
		long side_index;

		for (side_index = 0; side_index < k_vertices_per_triangle_count; side_index++)
		{
			if (m_edge_indices[side_index] == old_edge_index)
			{
				m_edge_indices[side_index] = new_edge_index;
				break;
			}
		}
		match_assert("c:\\prophets\\source\\tool\\lightmaps\\lightmap_intermediate_geometry.h", 181, side_index!=k_vertices_per_triangle_count);
	}

	real_plane3d m_plane;
	long m_vertex_indices[k_vertices_per_triangle_count];
	long m_edge_indices[k_vertices_per_triangle_count];
	long m_edge_designators[k_vertices_per_triangle_count];
	long m_strip_index;
	long m_section_solid_triangle_index;
	long m_section_index;
	long m_material_index;
	long m_part_index;
	bool m_valid;
};

class c_lightmap_intermediate_geometry
{
public:
	c_lightmap_intermediate_geometry(void);

	bool add_materials(tag_block const *materials);
	bool add_section(geometry_section const *section, long section_index, real_matrix4x3 const *transform);
	bool finish_building(tag_block *errors, long object_index);

	bool get_bounds(real_rectangle3d *bounds);
	real get_triangle_lightmap_scale(long triangle_index);
	void get_triangle_neighbors(long triangle_index, long *neighbor_indices);
	long other_triangle_index_from_edge(long edge_index, long triangle_index, bool triangle_side);

private:
	void add_vertex(s_add_part_data *data, long raw_vertex_index);
	void add_triangle(s_add_part_data *data, long strip_index, long raw_vertex_index0, long raw_vertex_index1, long raw_vertex_index2);
	void resolve_non_manifold_edges(void);
	void find_shared_edges(void);
	void construct_designators(void);
	void compute_validity(void);
	long get_filled_triangle_side(long edge_index, long triangle_index);

public:
	real_matrix4x3 m_transform;
	std::vector<c_lightmap_intermediate_vertex> m_vertices;
	std::vector<c_lightmap_intermediate_edge> m_edges;
	std::vector<c_lightmap_intermediate_triangle> m_triangles;
	long m_maximum_section_index;
	long m_object_index;
	tag_block const *m_materials;
};

#endif // __LIGHTMAP_INTERMEDIATE_GEOMETRY_H__
