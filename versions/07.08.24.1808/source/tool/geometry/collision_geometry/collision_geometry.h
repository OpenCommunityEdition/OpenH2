#ifndef __COLLISION_GEOMETRY_H__
#define __COLLISION_GEOMETRY_H__
#pragma once

/* ---------- headers */

#include "math/real_math.h"
#include "memory/array.h"
#include "physics/collision_bsp_definitions.h"

/* ---------- constants */

/* collision_geometry.parameter_flags */
enum
{
	_collision_geometry_verbose_bit = 0,

	NUMBER_OF_COLLISION_GEOMETRY_PARAMETER_FLAGS
};

/* collision_geometry.status_flags */
enum
{
	_collision_geometry_status_built_bsp3d_bit = 0,
	_collision_geometry_status_built_collision_geometry_bit,
	_collision_geometry_status_reduced_collision_geometry_bit,
	_collision_geometry_status_built_collision_bsp_bit
};

/* edge_tracker_triangle_entry.triangle_type */
enum
{
	_triangle_one_sided = 0,
	_triangle_two_sided,
	_triangle_two_sided_separate,

	NUMBER_OF_EDGE_TRACKER_TRIANGLE_TYPES
};

/* edge_tracker_entry.edge_type */
enum
{
	_edge_unassigned = 0,
	_edge_open_one_sided,
	_edge_open_two_sided,
	_edge_closed_one_sided,
	_edge_closed_two_sided_to_itself,
	_edge_closed_two_sided,
	_edge_closed_one_sided_to_two_sided,

	NUMBER_OF_EDGE_TRACKER_ENTRY_TYPES
};

/* ---------- forward declarations */

class collision_geometry;
class connected_geometry;
class error_report_state;
struct leaf_map_input_data;
union real_argb_color;

/* ---------- types */

/* The triangles of the connected geometry that a collision surface was made of. */
struct connected_triangle_designators
{
	array_template<long> triangle_designators;
};

struct collision_geometry_summary
{
	long plane_count;
	long bsp3d_node_count;
	long leaf_count;
	long surface_count;
	long edge_count;
	long vertex_count;
	long bsp2d_reference_count;
	long bsp2d_node_count;
};

struct edge_tracker_entry
{
	long edge_type;
	long triangle_entry_indices[2];
	long collision_edge_index;
};

struct edge_tracker_triangle_entry
{
	long connected_triangle_index;
	bool collision_surface_reversed;
	bool connected_triangle_reversed;
	long triangle_type;
	long edge_type;
	long edge_entry_index;
	long expected_collision_edge_index;
};

/* Assigns the triangles at an edge of the connected geometry to collision edges, which have only two sides. */
class edge_tracker
{
public:
	edge_tracker()
	{
		connected_geom = NULL;
		collision_geom = NULL;
		two_sided_separate_triangle_count = 0;
		two_sided_triangle_count = 0;
		one_sided_triangle_count = 0;
	}

	bool create_from_edge(connected_geometry *connected_geom, collision_geometry *collision_geom, long connected_edge_index);
	long add_edge_for_surface(long surface_index, bool reversed, long vertex0_index, long vertex1_index);

private:
	void create_triangle_entry(long connected_triangle_index, long triangle_type, bool collision_surface_reversed, bool connected_triangle_reversed);
	void join_triangle_entries(long entry0_index, long entry1_index, long edge_type);
	void create_open_triangle_entry(long entry_index, long edge_type);
	long join_triangles(long triangle_type_flags0, long triangle_type_flags1, bool allow_same_triangle, long edge_type);

public:
	connected_geometry *connected_geom;
	collision_geometry *collision_geom;
	long connected_edge_index;
	long used_triangle_count;
	long one_sided_triangle_count;
	long two_sided_triangle_count;
	long two_sided_separate_triangle_count;
	array_template<edge_tracker_entry> edges;
	array_template<edge_tracker_triangle_entry> triangles;
};

struct edge_reference
{
	long edge_index;
	real length_squared;
};

class collision_geometry
{
	friend class edge_tracker;

public:
	collision_geometry();
	~collision_geometry();

	void setup(connected_geometry *geometry, long geometry_section_index, error_report_state *error_state, unsigned long parameter_flags);

	bool build_collision_geometry();
	bool has_open_edges() const;
	bool reduce_collision_geometry();
	bool build_bsp3d();
	bool build_collision_bsp();
	bool split_leaves(array_template<long> const *leaf_chopped_by_plane_table);
	bool split_leaves_recursive(array_template<long> const *leaf_chopped_by_plane_table, long node_index, long depth);
	void split_leaf(long parent_designator, long leaf_index, long bsp_plane_index);

	bool check_geometry() const;
	bool check_bsp() const;
	void assert_geometry_valid() const;
	void assert_bsp_valid() const;
	void assert_plane_mappings_valid() const;

	void build_leaf_map_parameters(leaf_map_input_data *input);
	void report_summary(collision_geometry_summary *summary) const;
	bool valid_for_tag() const;
	bool has_collision_triangles() const;
	void write_to_tag(collision_bsp *bsp, array_template<long> const *material_remap_table) const;
	void write_bsp3d_to_tag(collision_bsp *bsp) const;
	bool read_bsp3d_from_tag(collision_bsp const *bsp);
	void write_collision_geometry_to_tag(collision_bsp *bsp, array_template<long> const *material_remap_table) const;
	void write_collision_bsp_to_tag(collision_bsp *bsp) const;

	long get_bsp_plane(long connected_plane_designator) const;
	long bsp3d_find_maximum_depth(long node_index) const;
	long collision_surface_polygon(long surface_index, real_point3d *const points) const;
	real collision_surface_area(long surface_index) const;
	bool surface_is_valid(long surface_index) const;
	void error_add_collision_vertex(long report_index, long vertex_index, real size, real_argb_color const *color) const;
	void error_add_collision_edge(long report_index, long edge_index, real_argb_color const *color) const;
	void error_add_collision_surface(long report_index, long surface_index, real_argb_color const *color) const;

private:
	static bool material_index_compare_function(long const *material_index0, long const *material_index1, void const *compare_data);

	long add_collision_vertex(long connected_point_index);
	long add_collision_edge(long connected_edge_index, long surface_index, bool reversed, long vertex0_index, long vertex1_index);
	long new_edge(long connected_edge_index);
	long add_surface_to_edge(long edge_index, bool collision_edge_side, long surface_index, long vertex0_index, long vertex1_index);
	long add_collision_surface(long connected_triangle_index, bool reversed);

	void build_edge_references(array_template<edge_reference> *edge_references) const;
	long count_edges(long surface_index) const;
	long surface_get_cluster_index(long surface_index) const;
	bool surfaces_can_be_merged(long surface0_index, long surface1_index) const;
	bool edge_removal_test_convex(long edge_index, long edge_side, short projection, bool projection_sign) const;
	bool try_and_merge_surfaces(long edge_index, long merge_surface_index, long extra_surface_index);
	void weld_edges(long edge0_index, long edge1_index, long remove_surface_index);
	void collapse_edge(long collapse_edge_index);
	void remap_elements();
	void fix_element_indices();

public:
	wchar_t name[32];
	unsigned long parameter_flags;
	unsigned long status_flags;
	real_rectangle3d world_bounds;

	array_template<large_bsp3d_node> bsp3d_nodes;
	array_template<real_plane3d> planes;
	long leaf_count;
	array_template<long> connected_to_bsp_plane_indices;
	array_template<long> bsp_to_connected_plane_indices;

	array_template<connected_triangle_designators> surface_to_connected_triangle_designators;
	array_template<large_collision_surface> surfaces;
	array_template<large_collision_edge> edges;
	array_template<large_collision_vertex> vertices;

	array_template<large_collision_leaf> leaves;
	array_template<large_bsp2d_reference> bsp2d_references;
	array_template<large_bsp2d_node> bsp2d_nodes;

	error_report_state *error_state;
	connected_geometry *geometry;
	long geometry_section_index;

	/* only while the collision geometry is built */
	long used_surface_count;
	long used_edge_count;
	long used_vertex_count;
	long open_edge_surface_index; // an invalid surface on the free sides of the open edges
	array_template<edge_tracker> edge_trackers;
	array_template<long> connected_triangle_to_surface_indices;
	array_template<long> connected_point_to_vertex_indices;

	/* only while the collision geometry is reduced */
	array_template<long> vertex_remap_table;
	array_template<long> edge_remap_table;
	array_template<long> surface_remap_table;

	long split_node_count; // while the leaves are split; the name is a guess
};

/* ---------- inline code */

/* of a plane that leaves so many polygons on its sides; the name is ours */
inline double bsp_plane_split_cost(long below_count, long above_count)
{
	return 2 * (below_count + above_count) + abs(below_count - above_count);
}

#endif // __COLLISION_GEOMETRY_H__
