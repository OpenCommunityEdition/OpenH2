#ifndef __STRUCTURE_BUILDER_H__
#define __STRUCTURE_BUILDER_H__
#pragma once

/* ---------- headers */

#include "math/integer_math.h"
#include "math/real_math_types.h"
#include "memory/array.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/files.h"

/* ---------- constants */

enum
{
	_structure_builder_parameter_verbose_bit = 0,
	_structure_builder_parameter_print_subcluster_distribution_bit,
	_structure_builder_parameter_write_leaf_map_bit,
	_structure_builder_parameter_convex_portals_only_bit,
	NUMBER_OF_STRUCTURE_BUILDER_PARAMETER_FLAGS
};

enum
{
	_structure_builder_status_found_portals_bit = 0,
	_structure_builder_status_cut_leaves_by_portals_bit,
	_structure_builder_status_clipped_portals_bit,
	_structure_builder_status_convex_portals_bit,
	_structure_builder_status_found_portal_planes_bit,
	_structure_builder_status_cut_leaves_by_portal_planes_bit,
	_structure_builder_status_built_portal_fragments_bit,
	_structure_builder_status_built_leaves_bit,
	_structure_builder_status_built_leaf_map_bit,
	_structure_builder_status_closed_leaf_connections_bit,
	_structure_builder_status_classified_leaf_connections_bit,
	_structure_builder_status_colored_fragments_bit,
	_structure_builder_status_collected_fragments_bit,
	_structure_builder_status_built_clusters_bit,
	_structure_builder_status_final_portals_and_clusters_bit,
	_structure_builder_status_sorted_bsp_bit,
	_structure_builder_status_chopped_triangles_bit,
	_structure_builder_status_removed_original_portals_bit,
	_structure_builder_status_built_render_bsp_bit,
	_structure_builder_status_built_subclusters_bit,
	_structure_builder_status_divided_triangles_by_subsection_bit,
	NUMBER_OF_STRUCTURE_BUILDER_STATUS_FLAGS
};

/* ---------- macros */

/* a designator of a portal of a cluster: reversed if the cluster is the second one of the portal */
#define PORTAL_DESIGNATOR(portal_index, reversed) (((portal_index) & MASK(31)) | ((reversed) ? LONG_MIN : 0))
#define PORTAL_DESIGNATOR_INDEX(designator) ((designator) & MASK(31))
#define PORTAL_DESIGNATOR_REVERSED(designator) (((designator) & LONG_MIN) != 0)

/* a designator of the plane of a portal: reversed if the portal faces the other way */
#define PORTAL_PLANE_DESIGNATOR(plane_index, reversed) (((plane_index) & MASK(31)) | ((reversed) ? LONG_MIN : 0))
#define PORTAL_PLANE_DESIGNATOR_INDEX(designator) ((designator) & MASK(31))
#define PORTAL_PLANE_DESIGNATOR_REVERSED(designator) (((designator) & LONG_MIN) != 0)

/* a designator of a triangle of a subcluster: reversed for the back of a triangle with two sides */
#define SUBCLUSTER_TRIANGLE_DESIGNATOR(triangle_index, reversed) (((triangle_index) & MASK(31)) | ((reversed) ? LONG_MIN : 0))
#define SUBCLUSTER_TRIANGLE_DESIGNATOR_INDEX(designator) ((designator) & MASK(31))
#define SUBCLUSTER_TRIANGLE_DESIGNATOR_REVERSED(designator) (((designator) & LONG_MIN) != 0)

/* ---------- types */

class collision_geometry;
class connected_geometry;
class error_report_state;

struct structure_builder_summary
{
	long portal_count;
	long cluster_count;
	long subcluster_count;
	long environment_object_palette_count;
	long environment_object_count;
};

struct temporary_environment_object_palette_entry
{
	char name[MAXIMUM_FILENAME_LENGTH + 1];
};

/* A designator is an index with its highest bit set for the other side: of a triangle, an edge, a plane or a portal. */

/* The part of a portal plane between two leaves. */
struct structure_builder_portal_fragment
{
	long leaf_indices[2];                         /* below and above the plane */
	real area;
	bool sliver;
	long point_count;
	long first_point_index;                       /* structure_builder_portal_plane.fragment_points */
	long color_indices[2];
	long portal_index;
};

/* The connected leaves on one side of a portal plane. */
struct structure_builder_portal_color
{
	long cluster_index;
};

struct structure_builder_portal_plane
{
	long connected_plane_designator;
	long bsp_plane_designator;
	real_plane3d plane;
	long plane_projection;
	bool plane_projection_sign;
	array_template<long> connected_triangle_designators;
	array_template<structure_builder_portal_fragment> fragments;
	array_template<real_point3d> fragment_points;
	array_template<unsigned long> adjacent_leaf_bitvectors[2];
	array_template<unsigned long> tested_connection_bitvectors[2];
	array_template<unsigned long> adjacent_connection_bitvectors[2];
	array_template<structure_builder_portal_color> colors;
	array_template<long> leaf_color_indices;
};

struct structure_builder_cluster_link
{
	long cluster_index;
	bool portal_side;
	bool valid;
	real area;
};

struct structure_builder_portal
{
	bool discarded;
	bool unconnected;
	long connected_material_index;
	long connected_plane_designator;
	real_plane3d plane;
	long plane_projection;
	bool plane_projection_sign;
	array_template<long> connected_triangle_indices;
	array_template<long> edge_designators;
	array_template<real_point3d> connected_points;
	array_template<real_point2d> projected_points;
	array_template<real_point3d> clipped_points;
	long portal_plane_index;
	long color_indices[2];
	array_template<long> fragment_indices;
	array_template<structure_builder_cluster_link> cluster_links;
	unsigned long flags;                          /* e_cluster_portal_bit */
	long bsp_plane_designator;
	short cluster_indices[2];
	real_point3d centroid;
	real bounding_radius;
	array_template<real_point3d> vertices;
};

struct structure_builder_subcluster
{
	real_rectangle3d bounds;
	bool discarded;
	long surface_count;
	array_template<long> triangle_designators;
};

struct structure_builder_cluster
{
	bool degenerate;
	long leaf_count;
	array_template<long> portal_designators;
	real_rectangle3d bounds;
	array_template<structure_builder_subcluster> subclusters;
	long sky_index;
};

/* The portals that close a connection of the leaf map. */
struct structure_builder_leaf_portal_connection
{
	array_template<long> portal_designators;
};

struct structure_builder_node
{
	real_rectangle3d bounds;
	byte_rectangle3d compressed_bounds;
};

struct leaf_surface_reference
{
	long connected_triangle_index;
	long bsp3d_node_index;
};

struct structure_builder_leaf
{
	long cluster_index;
	long sky_index;
	real_rectangle3d bounds;
	byte_rectangle3d compressed_bounds;
	array_template<leaf_surface_reference> surface_references;
};

class structure_builder
{
public:
	structure_builder();
	~structure_builder();

	void setup(connected_geometry *connected, collision_geometry *collision, error_report_state *error_state, unsigned long parameter_flags);

	bool build_structure_markers();
	bool build_environment_objects();
	bool build_portals_and_clusters();
	bool finalize_portals_and_clusters();
	bool sort_bsp();
	bool compute_cluster_properties();
	bool chop_triangles();
	bool divide_geometry_by_clusters();
	bool build_render_bsp();
	bool build_subclusters();
	bool divide_geometry_by_subclusters();
	bool remap_connected_indices(array_template<long> const *point_remap_table, array_template<long> const *vertex_remap_table, array_template<long> const *edge_remap_table, array_template<long> const *triangle_remap_table);

	void report_summary(structure_builder_summary *summary) const;
	void write_portals_and_clusters(structure_bsp *structure) const;
	void write_render_bsp(structure_bsp *structure) const;
	void write_structure_markers(structure_bsp *structure) const;
	void write_environment_objects(structure_bsp *structure) const;

	void assert_portals_valid() const;
	void assert_leaf_portal_connections_valid() const;
	void assert_clusters_valid() const;
	void assert_render_bsp_valid(bool finished) const;
	void assert_subclusters_valid() const;

private:
	/* structure_builder.cpp */
	void print_cluster_diagnostics(char const *description) const;
	void print_render_bsp_diagnostics() const;
	void print_subcluster_diagnostics(char const *description) const;

	/* structure_build_portals.cpp */
	bool find_portals();
	static void portal_found_connected_segment(long segment_index, array_template<long> const *connected_triangle_indices, array_template<long> const *connected_edge_designators, void const *data);
	long add_portal(long triangle_index, array_template<long> const *triangle_indices, array_template<long> const *edge_designator_loop);
	void discard_portal(long portal_index);
	void compute_portal_bounds(long portal_index, array_template<real_point2d> const *projected_points, array_template<real_point3d> const *points);
	void warn_about_exposed_edges() const;
	bool cut_leaves_by_portals();
	bool clip_portals_to_bsp();
	bool convex_portals();
	bool build_portal_planes();
	bool cut_leaves_by_portal_planes();
	bool build_portal_fragments();
	static void add_portal_fragment(structure_builder &builder, long portal_plane_index, long leaf0_index, long leaf1_index, long point_count, real_point3d const *points, real fragment_area);
	bool collect_portal_fragments();
	bool find_portal_leak(long portal_plane_index, long fragment_index, long leaf0_index, long leaf1_index);
	void generate_portal_leak_geometry(long portal_plane_index);
	bool collect_valid_portals();
	static bool valid_portal_comparison(structure_builder_portal const *portal0, structure_builder_portal const *portal1, void const *data);
	void update_portal_planes(array_template<long> const *plane_remap_table);
	void assert_portal_connected_triangles_are_valid(long portal_index) const;
	void assert_portal_connected_edges_are_valid(long portal_index) const;

	/* structure_build_clusters.cpp */
	bool build_leaf_map();
	bool close_leaf_connections();
	long close_leaf_connections_on_portal(long portal_index);
	void portal_plane_project_points(long portal_index, long point_count, real_point3d const *points, real_point2d *projected_points) const;
	void ensure_winding2d(long point_count, real_point2d *points) const;
	bool classify_leaf_connections();
	void mark_leaf_adjacent_to_portal(long portal_plane_index, bool leaf_above_plane, long leaf_index);
	long find_leaf_connection(long leaf0_index, long leaf1_index) const;
	bool build_leaves();
	bool color_portal_fragments();
	long color_portal_adjacent_leaf(long portal_plane_index, bool leaf_above_plane, long leaf_index, long connection_index, long color_index);
	bool connection_adjacent_to_portal(long portal_plane_index, bool leaf_above_plane, bool leaf_adjacent, long connection_index);
	bool build_clusters();
	void grow_cluster(long cluster_index, long leaf_index);
	void link_portal_to_cluster(long portal_designator, long cluster_index, real area);
	bool determine_portal_links(long portal_index);
	bool fix_degenerate_clusters();
	static bool degenerate_cluster_comparison(structure_builder_cluster const *cluster0, structure_builder_cluster const *cluster1, void const *data);
	long find_nearby_cluster(long leaf_index) const;
	long find_nearby_cluster_recursive(real_point3d const *point, real radius, long node_index, long *cluster_index) const;
	bool build_cluster_bounds();

	/* structure_build_render_bsp.cpp */
	bool build_render_leaves();
	bool build_render_nodes();
	void expand_node_bounds_recursive(long node_index, real_rectangle3d *parent_bounds);
	void compress_node_bounds(long node_index, real_rectangle3d const *parent_bounds);

	/* structure_build_subclusters.cpp */
	bool assign_triangles_to_subclusters(long cluster_index);
	bool expand_subcluster(long cluster_index, long subcluster_index, long *triangle_index, real_rectangle3d *expanded_bounds) const;
	void add_triangle_to_subcluster(long cluster_index, long subcluster_index, long triangle_index);
	void get_triangle_world_bounds(long triangle_index, real_rectangle3d *bounds) const;
	real compute_subcluster_score(long surface_count, real_rectangle3d const *bounds) const;
	bool merge_subclusters(long cluster_index);
	bool discard_empty_subclusters();
	static bool empty_subcluster_comparison(structure_builder_subcluster const *subcluster0, structure_builder_subcluster const *subcluster1, void const *data);

public:
	char name[32];
	unsigned long parameter_flags;
	unsigned long status_flags;

	array_template<structure_marker> markers;
	array_template<temporary_environment_object_palette_entry> environment_object_palette;
	array_template<structure_environment_object> environment_objects;

	/* the discarded portals and degenerate clusters come after these */
	long valid_portal_count;
	long valid_cluster_count;
	array_template<structure_builder_portal> portals;
	array_template<structure_builder_portal_plane> portal_planes;
	array_template<structure_builder_cluster> clusters;
	array_template<structure_builder_leaf_portal_connection> leaf_portal_connections;

	/* the sections of connected_geometry after those of the clusters */
	long sky_section_index;
	long not_in_world_section_index;

	struct leaf_map leaf_map;

	real_rectangle3d world_bounds;
	array_template<structure_builder_node> nodes;
	array_template<structure_builder_leaf> leaves;
	array_template<long> connected_triangle_subcluster_indices;

	error_report_state *error_state;
	connected_geometry *connected;
	collision_geometry *collision;

	array_template<long> original_triangle_indices;
	array_template<long> leaf_remap_table;        /* original to sorted */
	array_template<long> original_leaf_indices;   /* sorted to original */

	/* the shortest path from one side of a portal plane to the other one, within a cluster */
	long leak_portal_plane_index;
	long leak_fragment_index;
	long leak_path_length;
	long leak_leaf_indices[2];
	array_template<long> leak_path_leaf_indices;
	array_template<long> leak_path_connection_indices;
	array_template<real_point3d> leak_path_leaf_points;
	array_template<real_point3d> leak_path_connection_points;
};

#endif // __STRUCTURE_BUILDER_H__
