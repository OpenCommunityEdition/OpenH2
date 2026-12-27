#ifndef __RENDER_GEOMETRY_H__
#define __RENDER_GEOMETRY_H__
#pragma once

/* ---------- headers */

#include "math/real_math.h"
#include "memory/array.h"
#include "tool/geometry/connected_geometry/connected_geometry.h"

/* ---------- constants */

enum
{
	MAXIMUM_NODE_INDICES_PER_RENDER_VERTEX = 4,
	MAXIMUM_TEXCOORDS_PER_RENDER_VERTEX = 4,
	MAXIMUM_NODES_PER_RENDER_MODEL = 255,
	MAXIMUM_NODES_PER_RENDER_SECTION = 40
};

/* what geometry sections get for the visibility of their subparts */
enum
{
	_render_geometry_visibility_none = 0,
	_render_geometry_visibility_mopp,
	_render_geometry_visibility_bounds
};

/* what the tags can hold */
enum
{
	MAXIMUM_VERTICES_PER_RENDER_SECTION = SHORT_MAX,
	MAXIMUM_TRIANGLES_PER_RENDER_SECTION = UNSIGNED_SHORT_MAX,
	MAXIMUM_STRIP_INDICES_PER_RENDER_SECTION = UNSIGNED_SHORT_MAX,
	MAXIMUM_STRIP_SEGMENTS_PER_RENDER_SECTION = 0x4000,
	MAXIMUM_STRIP_SEGMENT_REFERENCES_PER_RENDER_SECTION = 0x4000,
	MAXIMUM_EXPLICIT_EDGES_PER_RENDER_SECTION = UNSIGNED_SHORT_MAX,
	MAXIMUM_FORWARD_SHARED_EDGE_GROUPS_PER_RENDER_SECTION = 512,
	MAXIMUM_FORWARD_SHARED_EDGES_PER_RENDER_SECTION = 0x4000,
	MAXIMUM_BACKWARD_SHARED_EDGE_GROUPS_PER_RENDER_SECTION = 512,
	MAXIMUM_BACKWARD_SHARED_EDGES_PER_RENDER_SECTION = 0x4000,
	MAXIMUM_SUBCLUSTERS_PER_RENDER_SECTION = 0x8000,
	MAXIMUM_SUBCLUSTER_BOUNDARIES_PER_RENDER_SECTION = 6144,
	MAXIMUM_RIGID_PLANE_GROUPS_PER_RENDER_SECTION = 65280,
	MAXIMUM_DSQ_VERTICES_PER_RENDER_SECTION = 0x10000,
	MAXIMUM_DSQ_STRIP_INDICES_PER_RENDER_SECTION = 0x40000,
	MAXIMUM_DSQ_SILHOUETTE_QUADS_PER_RENDER_SECTION = 0x10000,
	MAXIMUM_PARTS_PER_RENDER_SECTION = 255
};

enum
{
	MAXIMUM_MATERIALS_PER_RENDER_GEOMETRY = 1024,
	MAXIMUM_MARKER_GROUPS_PER_RENDER_GEOMETRY = 4096,
	MAXIMUM_MARKERS_PER_RENDER_MARKER_GROUP = 256,
	MAXIMUM_NODE_INDICES_PER_GEOMETRY_PART_CENTROID = 4
};

enum
{
	_render_geometry_status_built_geometry_bit = 0,
	_render_geometry_status_built_section_groups_bit,
	_render_geometry_status_built_node_maps_bit,
	_render_geometry_status_built_vertex_info_bit,
	_render_geometry_status_assigned_software_transform_flags_bit,
	_render_geometry_status_built_triangle_strips_bit,
	_render_geometry_status_built_centroids_and_bounds_bit,
	_render_geometry_status_built_marker_groups_bit,
	_render_geometry_status_built_edges_bit,
	_render_geometry_status_built_region_adjacencies_bit,
	_render_geometry_status_built_geometry_classifications_bit,
	_render_geometry_status_cleaned_shadow_manifolds_bit,
	_render_geometry_status_cleaned_region_adjacencies_bit,
	_render_geometry_status_built_shared_edge_groups_bit,
	_render_geometry_status_merged_section_geometry_bit,
	_render_geometry_status_built_points_bit,
	_render_geometry_status_built_rigid_plane_groups_bit,
	_render_geometry_status_built_dsq_info_bit,
	_render_geometry_status_built_strip_segments_and_subclusters_bit,
	NUMBER_OF_RENDER_GEOMETRY_STATUS_FLAGS
};

/* flags of render_part and render_vertex_info */
enum
{
	_render_part_software_transform_position_bit = 0,
	_render_part_software_transform_normal_bit,
	_render_part_transparent_bit,
	_render_part_software_transform_tangent_space_bit
};

/* flags of render_section */
enum
{
	_render_section_valid_shadow_manifold_bit = 0,
	_render_section_closed_shadow_manifold_bit,
	_render_section_open_edges_bit,
	_render_section_open_shadow_manifold_bit
};

/* two designators of a triangle or a vertex: the front and the back side */
enum
{
	_render_side_front = 0,
	_render_side_back,
	NUMBER_OF_RENDER_SIDES
};

enum
{
	_render_manifold_edge_class_shadow = 0,
	_render_manifold_edge_class_decal,
	NUMBER_OF_RENDER_MANIFOLD_EDGE_CLASSES
};

enum
{
	_render_manifold_edge_type_none = 0,
	_render_manifold_edge_type_implicit,
	_render_manifold_edge_type_explicit
};

#define CONNECTED_VERTEX_DESIGNATOR_INDEX_MASK 0x7FFFFFFF
#define CONNECTED_VERTEX_DESIGNATOR(vertex_index, backfacing) (((vertex_index) & CONNECTED_VERTEX_DESIGNATOR_INDEX_MASK) | ((backfacing) ? LONG_MIN : 0))
#define CONNECTED_VERTEX_DESIGNATOR_INDEX(designator) ((designator) & CONNECTED_VERTEX_DESIGNATOR_INDEX_MASK)
#define CONNECTED_VERTEX_DESIGNATOR_BACKFACING(designator) (((designator) & LONG_MIN) != 0)

#define CONNECTED_TRIANGLE_DESIGNATOR_INDEX_MASK 0x7FFFFFFF
#define CONNECTED_TRIANGLE_DESIGNATOR(triangle_index, backfacing) (((triangle_index) & CONNECTED_TRIANGLE_DESIGNATOR_INDEX_MASK) | ((backfacing) ? LONG_MIN : 0))
#define CONNECTED_TRIANGLE_DESIGNATOR_INDEX(designator) ((designator) & CONNECTED_TRIANGLE_DESIGNATOR_INDEX_MASK)
#define CONNECTED_TRIANGLE_DESIGNATOR_BACKFACING(designator) (((designator) & LONG_MIN) != 0)

/* ---------- forward declarations */

class error_report_state;
class structure_builder;
struct geometry_compression_info;
struct geometry_isq_info;
struct geometry_point;
struct geometry_point_data;
struct geometry_section;
struct geometry_section_info;
struct render_model_definition;
struct structure_bsp;
struct structure_builder_cluster;
struct structure_instanced_geometry_definition;

/* ---------- types */

/* where the triangles, vertices and edges of the connected geometry went; the triangles and vertices have a front and a back side */

struct connected_vertex_render_mapping
{
	long part_index;
	long vertex_indices[NUMBER_OF_RENDER_SIDES];
};

struct connected_triangle_render_mapping
{
	long part_index;
	long triangle_indices[NUMBER_OF_RENDER_SIDES];
};

struct render_manifold_edge_reference
{
	long section_index;
	long edge_class;
	long manifold_edge_index;
};

struct connected_edge_render_mapping
{
	array_template<render_manifold_edge_reference> manifold_edge_references;
};

struct render_vertex
{
	long connected_vertex_designator;
	real_point3d position;
	long node_indices[MAXIMUM_NODE_INDICES_PER_RENDER_VERTEX];
	real node_weights[MAXIMUM_NODE_INDICES_PER_RENDER_VERTEX];
	long compound_node_index;
	long section_point_index;
	real_vector3d normal;
	real_point2d texcoords[MAXIMUM_TEXCOORDS_PER_RENDER_VERTEX];
	connected_vertex_tangent_space tangent_spaces[MAXIMUM_TANGENT_SPACES_PER_CONNECTED_GEOMETRY];
};

struct render_triangle
{
	long connected_triangle_designator;
	long vertex_indices[k_vertices_per_triangle_count];
	long manifold_edge_designators[NUMBER_OF_RENDER_MANIFOLD_EDGE_CLASSES][k_edges_per_triangle_count];
	long subcluster_index;
	long implicit_edge_triangle_index;
	long indices_start_index;
	long rigid_node_index;
};

struct render_triangle_reference
{
	long connected_triangle_index;
	long part_index;
	long triangle_designator;
};

struct render_vertex_info
{
	unsigned long software_transform_flags;
	long rigid_node_index;
	bool triangles_are_rigid;
	long max_nodes_per_vertex;
};

/* triangles of a part that lie close together */
struct render_subpart
{
	array_template<long> triangle_indices;
	long section_start_index;
	long indices_length;
	long unknown14;
	real_rectangle3d bounds;
};

struct render_part
{
	long connected_material_index;
	long geometry_part_type;
	unsigned long flags;
	render_vertex_info vertex_info;
	long section_first_vertex_index;
	long section_first_triangle_index;
	long section_start_index;
	long section_first_indices_segment_index;
	array_template<render_vertex> vertices;
	array_template<render_triangle> triangles;
	array_template<long> indices;
	array_template<long> strip_triangle_designators;
	array_template<render_subpart> subparts;
	long vertex_count;
	long triangle_count;
	long indices_length;
	long strip_segment_count;
	real_rectangle3d bounds;
	long centroid_node_indices[MAXIMUM_NODE_INDICES_PER_RENDER_VERTEX];
	real centroid_node_weights[MAXIMUM_NODE_INDICES_PER_RENDER_VERTEX];
	long contributing_compound_node_count;
};

struct render_manifold_edge
{
	long connected_edge_index;
	long type;
	long part_index;
	long mapping_index;
	render_triangle_reference triangle_references[2];
};

struct render_explicit_edge
{
	long manifold_edge_index;
	long subcluster_index;
	long vertex_indices[2];
	long triangle_indices[2];
};

/* an edge between the sections of two regions, or an open edge */
struct render_shared_edge
{
	long connected_edge_index;
	array_template<render_triangle_reference> adjacent_triangle_references;
	long backward_shared_edge_index;
	long forward_shared_edge_index;
};

struct render_shared_edge_reference
{
	long shared_edge_index;
	long subcluster_index;
};

struct render_shared_edge_group
{
	long region_adjacency_index;
	long shared_edge_section_set_index;
	long section_reference_index;
	long subcluster_index;
	long first_shared_edge_offset;
	array_template<long> shared_edge_indices;
};

struct render_shared_edge_section_reference
{
	long section_index;
	array_template<long> triangle_reference_indices;
};

struct render_shared_edge_section_set
{
	array_template<render_shared_edge_section_reference> lower_section_references;
	array_template<render_shared_edge_section_reference> upper_section_references;
	array_template<long> shared_edge_indices;
};

struct render_region_adjacency
{
	long lower_region_index;
	long upper_region_index;
	array_template<render_shared_edge> shared_edges;
	array_template<render_shared_edge_section_set> shared_edge_section_sets;
	array_template<unsigned long> invalid_permutation_pairs;
	long first_forward_shared_edge_index;
	long first_backward_shared_edge_index;
};

struct render_region
{
	array_template<long> section_indices;
	array_template<long> lower_region_adjacency_indices;
	array_template<long> upper_region_adjacency_indices;
};

struct render_point
{
	long connected_point_index;
	array_template<long> vertex_indices;
	bool opaque;
	long rigid_node_index;
	long nodes_per_point;
};

struct render_rigid_point_group
{
	long first_point_index;
	long point_count;
	long rigid_node_index;
	long max_nodes_per_point;
};

struct render_rigid_plane_group
{
	long first_triangle_index;
	long triangle_count;
	long rigid_node_index;
	long part_index;
};

struct render_dsq_point
{
	array_template<long> vertex_indices;
};

struct render_dsq_vertex
{
	long connected_point_index;
	long plane_designator; /* TRIANGLE_PLANE_DESIGNATOR */
	long section_point_index;
};

struct render_dsq_triangle
{
	long vertex_indices[3];
};

struct render_dsq_silhouette_quad
{
	long vertex_indices[4];
	bool carmack;           /* the name is a guess; these quads come first */
};

struct render_dsq_info
{
	bool valid;
	array_template<render_dsq_point> dsq_points;
	array_template<render_dsq_vertex> dsq_vertices;
	array_template<render_dsq_triangle> dsq_triangles;
	array_template<long> dsq_strip_indices;
	array_template<render_dsq_silhouette_quad> dsq_silhouette_quads;
	array_template<unsigned long> dsq_silhouette_indices;   /* the constructor proves the type; the name is a guess */
	long dsq_strip_triangle_count;  /* the name is a guess */
	long carmack_silhouette_quad_count;
};

struct render_subcluster
{
	long first_strip_segment_reference_index;
	long strip_segment_reference_count;
	long first_explicit_edge_index;
	long explicit_edge_count;
	array_template<long> strip_segment_indices;
};

struct render_subcluster_boundary
{
	long lower_subcluster_index;
	long upper_subcluster_index;
	long first_explicit_edge_index;
	long explicit_edge_count;
};

struct render_strip_segment
{
	long section_triangle_index;
	long strip_start_index;
	long part_index;
};

struct render_strip_segment_reference
{
	long strip_segment_index;
	long part_index;
};

struct render_section_unknown4c
{
	long unknown0[9];
};

struct render_transparent_plane
{
	short section_index;
	short unknown : 1;
	short part_index : 15;
	real_plane3d plane;
};

struct render_section
{
	unsigned long flags;
	long geometry_classification;
	long section_group_index;
	real_rectangle3d bounds;
	render_vertex_info vertex_info;
	array_template<render_part> parts;
	array_template<long> connected_material_part_indices;
	array_template<render_section_unknown4c> unknown4c;
	long hardware_node_count;
	array_template<long> inverse_node_map;
	array_template<long> node_map;
	array_template<render_manifold_edge> manifold_edges[3];
	array_template<render_explicit_edge> explicit_edges;
	array_template<long> adjacent_section_indices;
	array_template<long> adjacent_shadow_casting_section_indices;
	array_template<render_shared_edge_group> forward_shared_edge_groups;
	array_template<render_shared_edge_group> backward_shared_edge_groups;
	long forward_shared_edge_count;
	long backward_shared_edge_count;
	array_template<render_shared_edge_group> open_edge_groups;
	array_template<render_shared_edge> open_edges;
	long shadow_casting_vertex_count;
	long shadow_casting_triangle_count;
	long shadow_casting_rigid_triangle_count;
	long shadow_casting_part_count;
	long opaque_point_count;
	long opaque_vertex_count;
	long opaque_part_count;
	long opaque_max_nodes_per_vertex;
	long transparent_max_nodes_per_vertex;
	array_template<render_vertex> vertices;
	array_template<render_triangle> triangles;
	array_template<long> indices;
	array_template<long> strip_triangle_designators;
	array_template<render_point> points;
	array_template<render_rigid_point_group> rigid_point_groups;
	array_template<render_rigid_plane_group> rigid_plane_groups;
	render_dsq_info dsq_info;
	array_template<render_subcluster> subclusters;
	array_template<render_subcluster_boundary> subcluster_boundaries;
	array_template<render_strip_segment> strip_segments;
	array_template<render_strip_segment_reference> strip_segment_references;
};

struct render_compound_node_influence
{
	long node_index;
	real node_weight;
	real node_weight_error;
};

struct render_compound_node
{
	real priority;
	array_template<render_compound_node_influence> influences;
};

/* the sections of one or several levels of detail; they have the same compound nodes */
struct render_section_group
{
	unsigned long LOD_flags;
	array_template<long> section_indices;
	array_template<render_compound_node> compound_nodes;
	array_template<long> compound_node_counts;       /* by the number of influences - 1 */
};

struct render_material_property
{
	word type;
	short int_value;
	real real_value;
};

struct render_material
{
	long shader_group_tag;
	wchar_t shader_name[256];
	long permutation_index;
	array_template<render_material_property> properties;
	byte breakable_surface_index;
};

struct render_marker
{
	long connected_marker_index;
	long region_index;
	long permutation_index;
	long node_index;
	real_orientation orientation;
};

struct render_marker_group
{
	wchar_t name[32];
	array_template<render_marker> markers;
};

struct render_geometry_optimizations
{
	long node_weight_denominator;
	bool build_compound_nodes;
	long minimum_compound_node_vertex_count;
	bool section_node_maps_include_split_node_indices;
	bool optimize_triangle_strips;
	bool sort_points_by_node;
	bool prioritize_compound_nodes_by_LOD_count;
	bool delete_unneeded_compound_nodes;
	bool force_node_maps;
};

struct render_geometry_summary
{
	long material_count;
	long section_count;
	long valid_shadow_manifold_count;
	long invalid_shadow_manifold_count;
};

class render_geometry
{
public:
	render_geometry();
	~render_geometry();

	void setup(connected_geometry const *geometry, structure_builder *builder, array_template<structure_builder_cluster> *clusters, array_template<render_material> *auxillary_override_render_materials, error_report_state *error_state);
	bool process(unsigned long tag_group, bool is_stripified, bool force_node_maps, bool split_subparts_by_rigid_node, long visibility_type);
	void report_summary(render_geometry_summary *out_summary) const;
	void write_to_render_model_tag(render_model_definition *render_model) const;
	void write_to_structure_tag(structure_bsp *structure) const;
	void write_to_instanced_geometry_definition(geometry_section *out_geometry_section, structure_instanced_geometry_definition *definition, array_template<structure_builder_cluster> *clusters) const;
	array_template<connected_triangle_render_mapping> const *get_connected_triangle_mappings() const
	{
		return &connected_triangle_mappings;
	}

	render_section const *get_section(long section_index) const
	{
		return sections.get_element(section_index);
	}

	void write_to_geometry_compression_info(geometry_compression_info *out_compression_info, long *out_compression_mask) const;
	void write_to_geometry_section(long section_index, geometry_section_info *out_geometry_section_info, geometry_section *out_geometry_section, long geometry_compression_flags, long visibility_type) const;
	void build_visibility_bounds(geometry_section *out_geometry_section, geometry_section_info const *geometry_section_info) const;
	void write_to_geometry_isq_info(long section_index, geometry_isq_info *out_isq_info) const;
	void write_to_geometry_point_data(long section_index, geometry_point_data *out_geometry_point_data) const;
	void write_to_geometry_point(geometry_point *point, long section_index, long vertex_index, bool use_node_map) const;

private:
	/* All of these are empty in the program: only the order, the arguments and which of them are called can be seen there (the first two and the last).
	The names of the others are guesses. */
	void assert_connected_geometry_is_valid() const;
	void assert_geometry_is_valid() const;
	void assert_materials_are_valid() const;
	void assert_regions_are_valid() const;
	void assert_connected_vertex_mappings_are_valid() const;
	void assert_connected_triangle_mappings_are_valid() const;
	void assert_connected_edge_mappings_are_valid() const;
	void assert_section_is_valid(long section_index) const;
	void assert_section_node_map_is_valid(long section_index) const;
	void assert_section_edges_are_valid(long section_index) const;
	void assert_triangle_reference_is_valid(long section_index, long part_index, long triangle_index, long vertex_index) const;
	void assert_section_points_are_valid(long section_index) const;
	void assert_section_rigid_plane_groups_are_valid(long section_index) const;
	void assert_section_dsq_info_is_valid(long section_index) const;
	void assert_part_is_valid(long section_index, long part_index) const;
	void assert_part_triangles_are_valid(long section_index, long part_index) const;
	void assert_part_strips_are_valid(long section_index, long part_index) const;
	void assert_section_subclusters_are_valid(long section_index) const;
	void assert_marker_groups_are_valid() const;
	void assert_region_adjacencies_are_valid() const;
	void assert_region_adjacency_is_valid(long region_adjacency_index) const;
	void assert_shared_edge_groups_are_valid(long section_index) const;
	void assert_section_groups_are_valid() const;
	void assert_compound_nodes_are_valid(long section_group_index) const;

	void build_geometry(long section_count);
	void build_sections(long section_count);
	long process_connected_triangle(long section_index, long part_index, long connected_triangle_index);
	void build_node_influences(long const *node_indices, real const *node_weights, long count, array_template<render_compound_node_influence> *out_influences) const;
	long smash_node_influences(long *node_indices, real *node_weights, long count);
	void sort_section_parts_by_type(long section_index);
	void assign_part_triangle_rigid_node_indices(long section_index, long part_index);
	void build_regions();
	void build_materials();
	void assign_subclusters_to_triangles();
	void build_section_groups();
	void build_node_maps(long maximum_nodes_per_model, long maximum_nodes_per_section);
	void build_compound_nodes(long section_group_index);
	void remap_vertex_compound_node_indices(long section_group_index, array_template<long> const *forward_map_table);
	void prioritize_and_sort_compound_nodes(long section_group_index);
	long split_compound_nodes(long section_group_index, long maximum_compound_node_count);
	void build_section_node_map(long section_group_index, long section_index);
	void sort_section_node_map(long section_group_index, long section_index);
	void build_vertex_info();
	void build_section_vertex_info(long section_index);
	void build_part_vertex_info(long section_index, long part_index);
	void skip_software_transform_flags();   /* the name is a guess */
	void assign_software_transform_flags();
	void offset_section_vertices(render_section *section);
	void build_triangle_strips();
	void build_triangle_lists();
	void build_part_triangle_list(long section_index, long part_index);
	void build_part_triangle_strip(long section_index, long part_index);
	long find_triangle_in_strip(long section_index, long part_index, long strip_index) const;
	void sort_part_vertices_in_strip_order(long section_index, long part_index);
	void sort_part_triangles_in_strip_order(long section_index, long part_index);
	void remap_connected_triangle_mappings(long section_index, long part_index, array_template<long> const *forward_map_table);
	void build_part_strip_triangle_designators(long section_index, long part_index);
	void build_centroids_and_bounds();
	void build_marker_groups();
	void build_edges();
	void process_connected_edge(long connected_edge_index);       /* empty; the name is a guess */
	/* No one calls these four: process_connected_edge has lost its body. Their names are guesses. */
	bool get_edge_triangle_references(long connected_edge_index, array_template<render_triangle_reference> *out_triangle_references) const;
	void add_adjacent_sections(long connected_edge_index, array_template<render_triangle_reference> *triangle_references, bool shadow_casting);
	void build_edge_manifold_edges(long connected_edge_index, array_template<render_triangle_reference> *triangle_references);
	void build_edge_region_adjacency(long connected_edge_index, array_template<render_triangle_reference> *triangle_references, bool allow_open_edge);

	/* only build_edge_region_adjacency calls these two; their names are guesses as well */
	void get_adjacent_regions(long connected_edge_index, array_template<render_triangle_reference> *triangle_references, array_template<long> *out_adjacent_region_indices, array_template<render_triangle_reference> *out_open_triangle_references) const;
	void add_open_edge(long connected_edge_index, render_triangle_reference const *open_triangle_reference);

	void sort_manifold_edges();
	void build_implicit_and_explicit_edges();
	void add_explicit_edge_to_section(long section_index, long manifold_edge_index);
	void build_region_adjacencies();
	void presort_region_adjacencies();
	void mark_invalid_section_pairs();
	void build_region_adjacency_invalid_permutation_pairs(long region_adjacency_index);
	void build_region_adjacency_shared_edge_section_sets(long region_adjacency_index, array_template<unsigned long> *processed_section_pairs, array_template<unsigned long> const *adjacent_section_pairs);
	void build_geometry_classifications();
	void clean_shadow_manifolds();
	void clean_section_shadow_manifold(long section_index);
	void delete_shadow_only_part(long section_index, long part_index);
	bool section_shadow_manifold_is_closed(long section_index);
	void build_connected_edge_mappings();
	void report_invalid_shadow_manifolds();
	void clean_region_adjacencies();
	void skip_shared_edge_groups();         /* the name is a guess */
	/* The names of these four are guesses: no one calls them but the second the third. */
	long add_shared_edge_groups(long section_index, long region_adjacency_index, long shared_edge_section_set_index, long section_reference_index);
	void build_shared_edge_groups();
	void split_shared_edge_group_by_subcluster(array_template<render_shared_edge_group> *shared_edge_groups, long shared_edge_group_index, long triangle_reference_index, array_template<render_shared_edge> const *shared_edges, array_template<render_shared_edge_reference> *out_shared_edge_references);
	void merge_open_edge_groups();

	void merge_section_geometry();
	void remap_everything();
	void build_points();
	void build_rigid_plane_groups();
	void build_dsq_info();
	void build_section_dsq_vertices(long section_index);                    /* the name is a guess */
	void build_section_dsq_strip_and_silhouette_quads(long section_index);  /* the name is a guess */
	void build_strip_segments_and_subclusters();
	void build_section_strip_segments_and_assign_to_subclusters(long section_index);
	void build_section_strip_segment_references(long section_index);
	void build_section_subcluster_boundaries(long section_index);
	bool build_subparts(real maximum_subpart_size);
	bool build_part_subparts(long section_index, long part_index, real maximum_subpart_size);
	static long get_triangle_rigid_node_index(render_section *section, render_part *part, long triangle_index);
	void get_triangle_bounds(long section_index, long part_index, long triangle_index, real_rectangle3d *out_bounds);
	void add_triangle_to_subpart(long section_index, long part_index, long subpart_index, long triangle_index, array_template<long> *triangle_subpart_indices);
	real evaluate_subpart(long triangle_count, real_rectangle3d const *bounds, real maximum_subpart_size) const;
	bool find_best_triangle_for_subpart(long section_index, long part_index, long subpart_index, long *out_triangle_index, real_rectangle3d *out_bounds, array_template<long> *triangle_subpart_indices, real maximum_subpart_size, long rigid_node_index);
	void sort_triangles_by_subpart();
	void sort_part_triangles_by_subpart(long section_index, long part_index);
	void build_transparent_planes();
	bool section_pair_test_flag(array_template<unsigned long> const *bitvector, long section_index1, long section_index2) const;
	void section_pair_set_flag(array_template<unsigned long> *bitvector, long section_index1, long section_index2, bool value) const;
	void status_update(long new_status_flag, bool performed);
	bool status_test_flag(long status_bit) const;
	long get_or_add_new_region_adjacency_index(long lower_region_index, long upper_region_index);
	long get_section_index_from_connected_permutation(connected_permutation const *permutation, long LOD_index) const;
	long find_first_triangle_reference_index_by_section(array_template<render_triangle_reference> const *triangle_references, long section_index, bool assert_if_duplicate) const;
	long get_part_type_from_connected_material_flags(unsigned long connected_material_flags) const;
	void get_strip_triangle_connected_point_indices(render_section const *section, render_triangle const *triangle, long *out_connected_point_indices) const;       /* the name is a guess */
	render_vertex const *get_vertex_const(render_section const *section, render_part const *part, long vertex_index, bool part_relative) const;
	render_triangle const *get_triangle_const(render_section const *section, render_part const *part, long triangle_index, bool part_relative) const;
	long get_strip_index_const(render_section const *section, render_part const *part, long index, bool part_relative) const;
	long get_strip_triangle_designator_const(render_section const *section, render_part const *part, long index, bool part_relative) const;
	render_triangle const *get_triangle_from_triangle_reference_const(render_triangle_reference const *triangle_reference);
	bool connected_geometry_valid_for_tag(unsigned long tag_group) const;
	bool valid_for_tag(unsigned long tag_group);
	bool section_valid_for_tag(long section_index, unsigned long tag_group);
	void tag_set_char(char *dest, long value, long range) const;
	void tag_set_byte(byte *dest, long value, long range) const;
	void tag_set_word(word *dest, long value, long range) const;
	void tag_set_short(short *dest, long value, long range) const;
	void tag_set_long(long *dest, long value, long range, bool allow_none) const;
	void tag_set_designator(long *dest, long value, long secondary_index_bits, bool has_flag, long primary_index_range, long secondary_index_range, bool allow_none) const;
	void print_section_diagnostics() const;
	void report_edges_without_manifold_edge(long report_index);
	void report_section_manifold_edges(long report_index, long coplanar_report_index, long section_index);
	static bool compare_parts_by_type_and_vertex_info_and_connected_material(render_part const *part1, render_part const *part2, void const *data);
	static bool compare_parts_by_type_and_connected_material(render_part const *part1, render_part const *part2, void const *data);
	static bool compare_connected_triangle_indices_by_material(long const *index1, long const *index2, void const *data);
	static bool compare_long_indices(long const *index1, long const *index2, void const *data);
	static bool compare_triangle_references_by_region_and_section(render_triangle_reference const *triangle_reference1, render_triangle_reference const *triangle_reference2, void const *data);
	static bool compare_triangles_by_rigid_node_index(render_triangle const *triangle1, render_triangle const *triangle2, void const *data);
	static bool compare_triangles_by_strip_start_index(render_triangle const *triangle1, render_triangle const *triangle2, void const *data);
	static bool compare_marker_groups_alphabetically(render_marker_group const *marker_group1, render_marker_group const *marker_group2, void const *data);
	static bool compare_manifold_edges_by_part(render_manifold_edge const *manifold_edge1, render_manifold_edge const *manifold_edge2, void const *data);
	static bool compare_region_adjacencies_by_upper_and_lower_region(render_region_adjacency const *region_adjacency1, render_region_adjacency const *region_adjacency2, void const *data);
	static bool compare_shared_edge_groups_by_region_adjacency_and_subcluster(render_shared_edge_group const *shared_edge_group1, render_shared_edge_group const *shared_edge_group2, void const *data);
	static bool compare_shared_edge_references_by_subcluster_and_index(render_shared_edge_reference const *shared_edge_reference1, render_shared_edge_reference const *shared_edge_reference2, void const *data);
	static bool compare_points_by_opaque_flag_and_node_and_nodes_per_point_and_first_vertex(render_point const *point1, render_point const *point2, void const *data);
	static bool compare_points_by_opaque_flag_and_first_vertex(render_point const *point1, render_point const *point2, void const *data);
	static bool compare_dsq_silhouette_quads_by_carmack_flag(render_dsq_silhouette_quad const *silhouette_quad1, render_dsq_silhouette_quad const *silhouette_quad2, void const *data);
	static bool compare_explicit_edges_by_subcluster(render_explicit_edge const *explicit_edge1, render_explicit_edge const *explicit_edge2, void const *data);
	static bool compare_compound_nodes_by_priority_and_influences(render_compound_node const *compound_node1, render_compound_node const *compound_node2, void const *data);
	static bool compare_compound_node_influences_by_node_index(render_compound_node_influence const *compound_node_influence1, render_compound_node_influence const *compound_node_influence2, void const *data);
	static bool compare_compound_node_influences_by_node_weight(render_compound_node_influence const *compound_node_influence1, render_compound_node_influence const *compound_node_influence2, void const *data);
	static bool compare_compound_node_influences_by_node_weight_error(render_compound_node_influence const *compound_node_influence1, render_compound_node_influence const *compound_node_influence2, void const *data);

public:
	wchar_t name[32];
	unsigned long status_flags;
	connected_geometry const *geometry;
	structure_builder const *builder;
	error_report_state *error_state;
	array_template<structure_builder_cluster> *clusters;
	bool has_shadow_manifolds;
	bool has_permutations;
	bool has_skinning;
	bool has_LODs;
	bool has_points;
	bool has_subclusters;
	bool split_subparts_by_rigid_node;
	bool has_dsq_info;
	bool has_open_edges;
	bool geometry_is_stripified;
	bool has_auxillary_override_render_materials;
	bool has_transparent_planes;
	long sky_section_index;
	bool force_node_maps;
	long visibility_type;
	render_geometry_optimizations optimizations;
	array_template<render_material> materials;
	array_template<connected_vertex_render_mapping> connected_vertex_mappings;
	array_template<connected_triangle_render_mapping> connected_triangle_mappings;
	array_template<connected_edge_render_mapping> connected_edge_mappings;
	array_template<render_section_group> section_groups;
	array_template<render_region> regions;
	array_template<render_section> sections;
	array_template<render_region_adjacency> region_adjacencies;
	array_template<unsigned long> invalid_section_pairs;
	array_template<render_material> *auxillary_override_render_materials;
	array_template<long> connected_material_render_material_indices;
	array_template<render_marker_group> marker_groups;
	array_template<render_transparent_plane> transparent_planes;
	bool node_relative;
	real_rectangle3d position_bounds;
	real_rectangle2d texcoord_bounds;
	real_rectangle2d secondary_texcoord_bounds;
};

/* ---------- globals */

/* the order of the vertices and of the edges of a triangle, seen from the front and from the back */
extern long const render_triangle_vertex_table[NUMBER_OF_RENDER_SIDES][k_vertices_per_triangle_count];
extern long const render_triangle_edge_table[NUMBER_OF_RENDER_SIDES][k_edges_per_triangle_count];

/* ---------- inlines */

inline bool render_geometry::section_pair_test_flag(array_template<unsigned long> const *bitvector, long section_index1, long section_index2) const
{
	long lower_section_index = MIN(section_index1, section_index2);
	long upper_section_index = MAX(section_index1, section_index2);

	long section_pair_index = upper_section_index * (upper_section_index - 1) / 2 + lower_section_index;

	return bitvector->bit_vector_test_flag(section_pair_index);
}

#endif // __RENDER_GEOMETRY_H__
