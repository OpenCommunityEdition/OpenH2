#ifndef __LIGHTMAP_INTERMEDIATE_GEOMETRY_H__
#define __LIGHTMAP_INTERMEDIATE_GEOMETRY_H__
#pragma once

/* ---------- headers */

#include "architect/h2alang/h2alang.h"
#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "tag_files/tag_groups.h"
#include "tool/lightmaps/lightmap_memory.h"
#include "tool/lightmaps/lightmaps_util.h"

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
#define EDGE_TRIANGLE_DESIGNATOR_BUILD(triangle_index, triangle_side, edge_side) (((triangle_index) & 0x1FFFFFFF) | (((triangle_side) << 29) & 0x60000000) | ((edge_side) ? FLAG(31) : 0))
#define EDGE_TRIANGLE_DESIGNATOR_INDEX(designator) ((designator) & 0x1FFFFFFF)
#define EDGE_TRIANGLE_DESIGNATOR_TRIANGLE_SIDE(designator) (((designator) >> 29) & 3)
#define EDGE_TRIANGLE_DESIGNATOR_EDGE_SIDE(designator) (TEST_FLAG(designator, 31))

/* A triangle knows its three edges: the edge's index and the side of the edge the triangle is on. */
#define TRIANGLE_EDGE_DESIGNATOR_BUILD(edge_index, edge_side) (((edge_index) & 0x7FFFFFFF) | ((edge_side) ? FLAG(31) : 0))
#define TRIANGLE_EDGE_DESIGNATOR_INDEX(designator) ((designator) & 0x7FFFFFFF)
#define TRIANGLE_EDGE_DESIGNATOR_SIDE(designator) (TEST_FLAG(designator, 31))

/* ---------- types */

struct bitmap_data;
struct geometry_section;
struct s_add_part_data;

/* The light that comes to one point of a triangle without going there directly from a light. */
struct s_indirect_illumination_entry
{
	real_rgb_radiance radiance;
};

/* The light that comes to one vertex, as a vector: its length is the intensity. */
struct s_incident_radiosity
{
	real_vector3d vector;
};

/* ---------- classes */

/* Where a vertex came from. */
class c_lightmap_vertex
{
public:
	short m_section_index;
	short m_material_index;
	short m_part_index;
	long m_section_vertex_index;
};

class c_lightmap_mesh_vertex
{
public:
	real_point3d m_position;
	real_vector3d m_normal;
	real_point2d m_texcoord;
};

class c_lightmap_edge
{
public:
	c_lightmap_edge(long vertex_index0, long vertex_index1)
	{
		m_vertex_indices[0] = MIN(vertex_index0, vertex_index1);
		m_vertex_indices[1] = MAX(vertex_index0, vertex_index1);
		m_triangle_index_count = 0;
		m_triangle_designators[0] = NONE;
		m_triangle_designators[1] = NONE;
		m_shared_edge_index = NONE;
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
			error(_error_log, c_string_resource(3844).c_str());
			exit(0);
		}
	}

	long remove_triangle_num(long triangle_num)
	{
		match_assert("e:\\h2v\\main\\source\\h2tool\\lightmaps\\lightmap_intermediate_geometry.h", 151, triangle_num>=0 && triangle_num<m_triangle_index_count);
		match_assert("e:\\h2v\\main\\source\\h2tool\\lightmaps\\lightmap_intermediate_geometry.h", 152, m_triangle_index_count>0 && m_triangle_index_count < 8);

		long triangle_index = m_triangle_indices[triangle_num];

		m_triangle_index_count--;
		m_triangle_indices[triangle_num] = m_triangle_indices[m_triangle_index_count];

		return triangle_index;
	}

	void add_triangle_designator(long triangle_index, long triangle_side, bool edge_side)
	{
		long triangle_designator = EDGE_TRIANGLE_DESIGNATOR_BUILD(triangle_index, triangle_side, edge_side);
		long destination_side = edge_side != 0;

		match_assert("e:\\h2v\\main\\source\\h2tool\\lightmaps\\lightmap_intermediate_geometry.h", 168, m_triangle_designators[destination_side]==NONE);
		m_triangle_designators[destination_side] = triangle_designator;
	}

	long m_vertex_indices[k_vertices_per_edge_count];
	long m_triangle_indices[k_maximum_triangles_per_edge];
	long m_triangle_designators[k_sides_per_edge_count];
	long m_triangle_index_count;
	long m_shared_edge_index;
	real m_length;
};

/* The part of a triangle that the tests of rays need. */
class c_lightmap_mesh_triangle
{
public:
	enum
	{
		_valid_bit = 0,
		_transparent_bit,
		_opaque_bit,
		_alpha_tested_bit,
		_unlit_bit,
		_unrasterized_bit,
		_dislikes_photons_bit,

		/* one for each side: the coordinates of the side are those of the opposite direction */
		_first_side_reversed_bit,
		_ignored_by_lightmapper_bit = _first_side_reversed_bit + k_edges_per_triangle_count
	};

	c_lightmap_mesh_triangle()
	{
		m_two_sided_triangle_index = NONE;
		SET_FLAG(m_flags, _valid_bit, true);
	}

	bool test_flag(long bit) const
	{
		return TEST_FLAG(m_flags, bit);
	}

	bool is_valid() const
	{
		return TEST_FLAG(m_flags, _valid_bit);
	}

	bool is_transparent() const
	{
		return TEST_FLAG(m_flags, _transparent_bit);
	}

	bool is_opaque() const
	{
		return TEST_FLAG(m_flags, _opaque_bit);
	}

	bool is_alpha_tested() const
	{
		return TEST_FLAG(m_flags, _alpha_tested_bit);
	}

	bool is_two_sided() const
	{
		return m_two_sided_triangle_index != NONE;
	}

	bool is_unlit() const
	{
		return TEST_FLAG(m_flags, _unlit_bit);
	}

	bool is_unrasterized() const
	{
		return TEST_FLAG(m_flags, _unrasterized_bit);
	}

	bool dislikes_photons() const
	{
		return TEST_FLAG(m_flags, _dislikes_photons_bit);
	}

	bool is_used_by_lightmapper() const
	{
		return !TEST_FLAG(m_flags, _ignored_by_lightmapper_bit);
	}

	/* false if the triangle goes from the first vertex to the second, true if it goes the other way */
	bool get_edge_side(long vertex_index0, long vertex_index1) const
	{
		long side_index;
		bool edge_side = false;
		bool found = false;

		for (side_index = 0; side_index < k_vertices_per_triangle_count; side_index++)
		{
			long previous_side_index = (side_index + 2) % k_vertices_per_triangle_count;
			long next_side_index = (side_index + 1) % k_vertices_per_triangle_count;

			if (m_vertex_indices[side_index] == vertex_index0)
			{
				if (m_vertex_indices[next_side_index] == vertex_index1)
				{
					edge_side = false;
					found = true;
					break;
				}
				else if (m_vertex_indices[previous_side_index] == vertex_index1)
				{
					edge_side = true;
					found = true;
					break;
				}
			}
		}
		match_assert("e:\\h2v\\main\\source\\h2tool\\lightmaps\\lightmap_intermediate_geometry.h", 291, found);

		return edge_side;
	}

	real_plane3d m_plane;
	long m_vertex_indices[k_vertices_per_triangle_count];
	s_plucker_coordinates m_side_plucker_coordinates[k_edges_per_triangle_count];
	short m_material_index;
	short m_flags;
	long m_two_sided_triangle_index;
	long m_projection;
	real m_projected_area;

	/* the last ray that was tested and where it meets the plane */
	mutable long m_last_ray_identifier;
	mutable real m_last_ray_distance;
};

class c_lightmap_triangle
{
public:
	c_lightmap_triangle()
	{
		m_edge_indices[0] = NONE;
		m_edge_indices[1] = NONE;
		m_edge_indices[2] = NONE;
		m_edge_designators[0] = NONE;
		m_edge_designators[1] = NONE;
		m_edge_designators[2] = NONE;
		m_indirect_illumination_side_count = NONE;
		m_first_indirect_illumination_entry_index = NONE;
		m_indirect_illumination_entry_count = NONE;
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
		match_assert("e:\\h2v\\main\\source\\h2tool\\lightmaps\\lightmap_intermediate_geometry.h", 349, side_index!=k_vertices_per_triangle_count);
	}

	long m_edge_indices[k_vertices_per_triangle_count];
	long m_edge_designators[k_vertices_per_triangle_count];
	short m_strip_index;
	short m_section_solid_triangle_index;
	short m_section_index;
	short m_part_index;
	short m_sky_region_index;

	/* the entries lie on the triangle in rows, of which every one is one shorter than the one before */
	long m_indirect_illumination_side_count;
	long m_first_indirect_illumination_entry_index;
	long m_indirect_illumination_entry_count;
};

/* What the lightmapper needs to know of a shader. */
class c_lightmap_material
{
public:
	bool passes_alpha_test(real_point2d const *texcoord) const;
	void get_transmission(real_point2d const *texcoord, real_linear_rgb_color *transmission) const;

	bitmap_data const *m_diffuse_map;
	bitmap_data const *m_alphatest_map;
	bitmap_data const *m_translucent_map;
	real m_resolution_scale;
	real m_diffuse_scale;
	real m_foliage_scale;
	real_linear_rgb_color m_translucent_color;
	real m_translucent_alpha;
	bool m_ignored_by_lightmapper;
};

typedef c_lightmap_block_array<s_indirect_illumination_entry> c_indirect_illumination_entries;
typedef c_lightmap_block_array<s_incident_radiosity> c_incident_radiosities;

class c_lightmap_geometry
{
public:
	c_lightmap_geometry();

	bool add_materials(tag_block const *materials);
	bool add_section(geometry_section const *section, long section_index, real_matrix4x3 const *transform, bool force_triangle_list, bool unlit, bool unrasterized);
	void add_sky_surfaces();
	bool finish_building(tag_block *errors, long object_index);
	bool get_bounds(real_rectangle3d *bounds);

	void compute_indirect_illumination_entries(class i_nug_owner *proxy, c_indirect_illumination_entries *entries, real_matrix4x3 const *transform, char const *description, bool only_reserve);
	void get_indirect_illumination(c_indirect_illumination_entries *entries, long triangle_index, real u, real v, real_matrix4x3 const *transform, real_rgb_radiance *radiance);

	void compute_incident_radiosities(class i_nug_owner *proxy, c_incident_radiosities *incident_radiosities, c_indirect_illumination_entries *entries, real_matrix4x3 const *transform, char const *description, bool only_reserve);

	/* prints how much memory the geometry takes, and returns it */
	long report_memory_usage(long depth) const;

	bool has_triangles() const;
	real get_triangle_lightmap_resolution_scale(long triangle_index);
	real get_triangle_lightmap_diffuse_scale(long triangle_index);
	bitmap_data const *get_triangle_diffuse_map(long triangle_index);
	bool triangle_dislikes_photons(long triangle_index);
	void get_triangle_neighbors(long triangle_index, long *neighbor_indices);
	long other_triangle_index_from_edge(long edge_index, long triangle_index, bool triangle_side);
	bool vertices_match(long vertex_index0, long vertex_index1) const;
	void add_triangle_to_error_report(class error_report_state *errors, long report_index, long triangle_index, bool outline, real_argb_color const *color);

private:
	void add_vertex(s_add_part_data *data, long vertex_index, real_point3d const *position, real_vector3d const *normal, real_point2d const *texcoord);
	void add_section_vertex(s_add_part_data *data, long raw_vertex_index);
	void add_triangle(s_add_part_data *data, long strip_index, long raw_vertex_index0, long raw_vertex_index1, long raw_vertex_index2);
	void resolve_non_manifold_edges();
	void find_shared_edges();
	void construct_designators();
	void compute_validity();
	void compute_two_sided_triangles();
	void compute_two_sided_triangles(long first_triangle_index, long end_triangle_index);
	void compute_plucker_coordinates();
	long get_filled_triangle_side(long edge_index, long triangle_index);

public:
	real_matrix4x3 m_transform;
	std::vector<c_lightmap_vertex, c_lightmap_allocator<c_lightmap_vertex > > m_intermediate_vertices;
	std::vector<c_lightmap_mesh_vertex, c_lightmap_allocator<c_lightmap_mesh_vertex > > m_vertices;
	std::vector<c_lightmap_edge, c_lightmap_allocator<c_lightmap_edge > > m_edges;
	std::vector<c_lightmap_triangle, c_lightmap_allocator<c_lightmap_triangle > > m_triangles;
	std::vector<c_lightmap_mesh_triangle, c_lightmap_allocator<c_lightmap_mesh_triangle > > m_mesh_triangles;
	std::vector<c_lightmap_material, c_lightmap_allocator<c_lightmap_material > > m_materials;

	/* the triangles of the sky have their region instead of a section */
	std::vector<long, c_lightmap_allocator<long> > m_sky_region_to_sky_index;
	std::vector<bool, c_lightmap_allocator<bool> > m_sky_region_is_checkerboard;

	long m_maximum_section_index;
	long m_object_index;
	tag_block const *m_material_block;
};

#endif // __LIGHTMAP_INTERMEDIATE_GEOMETRY_H__
