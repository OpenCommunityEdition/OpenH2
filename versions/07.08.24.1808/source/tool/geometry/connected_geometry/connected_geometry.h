#ifndef __CONNECTED_GEOMETRY_H__
#define __CONNECTED_GEOMETRY_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "memory/array.h"
#include "tag_files/files.h"

/* ---------- constants */

enum
{
	k_vertices_per_line_count = 2,
	k_vertices_per_triangle_count = 3,
	k_edges_per_triangle_count = 3
};

enum
{
	MAXIMUM_NODE_INDICES_PER_CONNECTED_POINT = 4,
	MAXIMUM_TEXCOORDS_PER_CONNECTED_VERTEX = 4,
	MAXIMUM_TANGENT_SPACES_PER_CONNECTED_GEOMETRY = 2,
	MAXIMUM_LOD_SECTIONS_PER_CONNECTED_PERMUTATION = 6
};

/* designators: an index, and in the high bits where in the other element this one is */

enum
{
	POINT_EDGE_DESIGNATOR_INDEX_MASK = 0x7FFFFFFF,
	POINT_EDGE_DESIGNATOR_ENDPOINT_SHIFT = 31,
	POINT_EDGE_DESIGNATOR_SECONDARY_INDEX_BITS = 1,
	POINT_EDGE_DESIGNATOR_SECONDARY_INDEX_RANGE = 2,
	POINT_EDGE_DESIGNATOR_HAS_FLAG = false,

	VERTEX_TRIANGLE_DESIGNATOR_INDEX_MASK = 0x3FFFFFFF,
	VERTEX_TRIANGLE_DESIGNATOR_VERTEX_SHIFT = 30,
	VERTEX_TRIANGLE_DESIGNATOR_SECONDARY_INDEX_BITS = 2,
	VERTEX_TRIANGLE_DESIGNATOR_SECONDARY_INDEX_RANGE = 3,
	VERTEX_TRIANGLE_DESIGNATOR_HAS_FLAG = false,

	EDGE_TRIANGLE_DESIGNATOR_INDEX_MASK = 0x1FFFFFFF,
	EDGE_TRIANGLE_DESIGNATOR_EDGE_SHIFT = 29,
	EDGE_TRIANGLE_DESIGNATOR_SECONDARY_INDEX_BITS = 2,
	EDGE_TRIANGLE_DESIGNATOR_SECONDARY_INDEX_RANGE = 3,
	EDGE_TRIANGLE_DESIGNATOR_HAS_FLAG = true,

	TRIANGLE_EDGE_DESIGNATOR_INDEX_MASK = 0x7FFFFFFF
};

enum
{
	_connected_geometry_parameter_verbose_bit = 0,
	_connected_geometry_parameter_ignore_regions_bit,
	_connected_geometry_parameter_ignore_LODs_bit,
	_connected_geometry_parameter_separate_transparent_materials_by_plane_bit,
	NUMBER_OF_CONNECTED_GEOMETRY_PARAMETER_FLAGS
};

enum
{
	_connected_geometry_load_sections_bit = 0,
	_connected_geometry_load_sections_by_node_bit,
	_connected_geometry_load_collision_bit,
	_connected_geometry_load_shaders_bit,
	_connected_geometry_load_environment_shaders_bit,
	_connected_geometry_load_shaders_using_collections_bit,
	_connected_geometry_load_shaders_using_directories_bit,
	_connected_geometry_load_legacy_shader_names_bit,
	_connected_geometry_load_only_last_file_bit,
	NUMBER_OF_CONNECTED_GEOMETRY_LOAD_PARAMETER_FLAGS
};

enum
{
	_connected_geometry_process_transform_points_node_relative_bit = 0,
	_connected_geometry_process_weld_points_bit,
	_connected_geometry_process_weld_vertices_bit,
	_connected_geometry_process_build_tangent_space_bit,
	_connected_geometry_process_build_edges_bit,
	_connected_geometry_process_check_edges_bit, /* guessed: the third argument of the edge builder */
	_connected_geometry_process_remove_seam_sealers_bit,
	_connected_geometry_process_remove_degenerate_triangles_bit,
	_connected_geometry_process_build_breakable_surfaces_bit,
	_connected_geometry_process_build_planes_bit,
	_connected_geometry_process_build_conveyor_surfaces_bit,
	_connected_geometry_process_compute_world_bounds_bit,
	_connected_geometry_process_remove_duplicate_markers_bit,
	_connected_geometry_process_report_degenerate_triangles_bit,
	NUMBER_OF_CONNECTED_GEOMETRY_PROCESS_FLAGS
};

enum
{
	_connected_geometry_organize_sort_by_section_bit = 0,
	_connected_geometry_organize_separate_vertices_by_section_bit,
	_connected_geometry_organize_separate_vertices_by_material_bit,
	NUMBER_OF_CONNECTED_GEOMETRY_ORGANIZE_FLAGS
};

enum
{
	/* how points, vertices, edges and triangles relate to sections */
	_connected_geometry_status_points_separated_by_section_bit = 0,
	_connected_geometry_status_points_sorted_by_section_bit,
	_connected_geometry_status_vertices_separated_by_section_bit,
	_connected_geometry_status_vertices_separated_by_material_bit,
	_connected_geometry_status_vertices_sorted_by_section_bit,
	_connected_geometry_status_edges_separated_by_section_bit,
	_connected_geometry_status_edges_sorted_by_section_bit,
	_connected_geometry_status_triangles_separated_by_section_bit,
	_connected_geometry_status_triangles_sorted_by_section_bit,
	NUMBER_OF_CONNECTED_GEOMETRY_STATUS_RELATION_FLAGS,

	/* what add_intermediate_geometry() still has to add */
	_connected_geometry_status_adding_materials_bit = NUMBER_OF_CONNECTED_GEOMETRY_STATUS_RELATION_FLAGS,
	_connected_geometry_status_legacy_material_names_bit,
	_connected_geometry_status_adding_nodes_bit,
	_connected_geometry_status_adding_markers_bit,
	_connected_geometry_status_adding_environment_objects_bit,
	_connected_geometry_status_adding_vertices_and_triangles_bit,

	_connected_geometry_status_built_geometry_bit,
	_connected_geometry_status_points_node_relative_bit,
	_connected_geometry_status_welded_points_bit,
	_connected_geometry_status_built_triangle_tangent_space_bit,
	_connected_geometry_status_welded_vertices_bit,
	_connected_geometry_status_built_vertex_tangent_space_bit,
	_connected_geometry_status_built_edges_bit,
	_connected_geometry_status_removed_seam_sealers_bit,
	_connected_geometry_status_built_breakable_surfaces_bit,
	_connected_geometry_status_built_planes_bit,
	_connected_geometry_status_built_conveyor_surfaces_bit,
	_connected_geometry_status_built_world_bounds_bit,
	_connected_geometry_status_marked_precise_geometry_bit,
	_connected_geometry_status_validated_shaders_bit,
	_connected_geometry_status_built_clusters_bit,
	_connected_geometry_status_separated_sky_bit,
	NUMBER_OF_CONNECTED_GEOMETRY_STATUS_FLAGS
};

enum
{
	_connected_material_type_normal = 0,
	_connected_material_type_sky,
	_connected_material_type_portal,
	_connected_material_type_weatherpoly,
	_connected_material_type_seamsealer,
	_connected_material_type_media,
	_connected_material_type_unused,
	NUMBER_OF_CONNECTED_MATERIAL_TYPES
};

enum
{
	_connected_material_structure_bit = 0,
	_connected_material_has_shader_bit,
	_connected_material_collision_bsp_bit,
	_connected_material_precise_bit,
	_connected_material_dislikes_photons_bit,
	_connected_material_ignored_by_lightmapper_bit,
	_connected_material_render_bit,
	_connected_material_render_visible_bit,
	_connected_material_render_two_sided_bit,
	_connected_material_render_shadow_casting_bit,
	_connected_material_render_transparent_bit,
	_connected_material_render_offset_bit,
	_connected_material_render_decalable_bit,
	_connected_material_collision_bit,
	_connected_material_collision_ladder_bit,
	_connected_material_collision_two_sided_bit,
	_connected_material_collision_breakable_bit,
	_connected_material_collision_invisible_bit,
	_connected_material_collision_separate_sides_bit,
	_connected_material_collision_conveyor_bit,
	_connected_material_unknown20_bit,
	_connected_material_portal_deafening_bit,

	/* the order of the flags of a portal in the structure bsp */
	_connected_material_portal_one_way_bit,
	_connected_material_portal_door_bit,
	_connected_material_portal_no_way_bit,
	_connected_material_portal_one_way_reversed_bit,
	NUMBER_OF_CONNECTED_MATERIAL_FLAGS
};

enum
{
	_connected_material_texcoord_usage_default = 0,
	_connected_material_texcoord_usage_none,
	_connected_material_texcoord_usage_anisotropic,
	NUMBER_OF_CONNECTED_MATERIAL_TEXCOORD_USAGES
};

enum
{
	_connected_tangent_space_type_none = 0,
	_connected_tangent_space_type_2d,
	_connected_tangent_space_type_1d,
	_connected_tangent_space_type_degenerate_2d,
	_connected_tangent_space_type_degenerate_1d,
	NUMBER_OF_CONNECTED_TANGENT_SPACE_TYPES
};

/* ---------- macros */

#define POINT_EDGE_DESIGNATOR_ENDPOINT_MASK 0x80000000UL
#define VERTEX_TRIANGLE_DESIGNATOR_VERTEX_MASK 0xC0000000UL
#define EDGE_TRIANGLE_DESIGNATOR_EDGE_MASK 0x60000000UL

#define POINT_EDGE_DESIGNATOR(edge_index, endpoint) (((edge_index) & POINT_EDGE_DESIGNATOR_INDEX_MASK) | (((endpoint) << POINT_EDGE_DESIGNATOR_ENDPOINT_SHIFT) & POINT_EDGE_DESIGNATOR_ENDPOINT_MASK))
#define POINT_EDGE_DESIGNATOR_INDEX(designator) ((designator) & POINT_EDGE_DESIGNATOR_INDEX_MASK)
#define POINT_EDGE_DESIGNATOR_ENDPOINT(designator) (((designator) & POINT_EDGE_DESIGNATOR_ENDPOINT_MASK) >> POINT_EDGE_DESIGNATOR_ENDPOINT_SHIFT)

#define VERTEX_TRIANGLE_DESIGNATOR(triangle_index, vertex) (((triangle_index) & VERTEX_TRIANGLE_DESIGNATOR_INDEX_MASK) | (((vertex) << VERTEX_TRIANGLE_DESIGNATOR_VERTEX_SHIFT) & VERTEX_TRIANGLE_DESIGNATOR_VERTEX_MASK))
#define VERTEX_TRIANGLE_DESIGNATOR_INDEX(designator) ((designator) & VERTEX_TRIANGLE_DESIGNATOR_INDEX_MASK)
#define VERTEX_TRIANGLE_DESIGNATOR_VERTEX(designator) (((designator) & VERTEX_TRIANGLE_DESIGNATOR_VERTEX_MASK) >> VERTEX_TRIANGLE_DESIGNATOR_VERTEX_SHIFT)

#define EDGE_TRIANGLE_DESIGNATOR(triangle_index, edge, reversed) \
	(((triangle_index) & EDGE_TRIANGLE_DESIGNATOR_INDEX_MASK) | \
	(((edge) << EDGE_TRIANGLE_DESIGNATOR_EDGE_SHIFT) & EDGE_TRIANGLE_DESIGNATOR_EDGE_MASK) | \
	((reversed) ? LONG_MIN : 0))
#define EDGE_TRIANGLE_DESIGNATOR_INDEX(designator) ((designator) & EDGE_TRIANGLE_DESIGNATOR_INDEX_MASK)
#define EDGE_TRIANGLE_DESIGNATOR_EDGE(designator) (((designator) & EDGE_TRIANGLE_DESIGNATOR_EDGE_MASK) >> EDGE_TRIANGLE_DESIGNATOR_EDGE_SHIFT)
#define EDGE_TRIANGLE_DESIGNATOR_REVERSED(designator) (((designator) & LONG_MIN) != 0)

#define TRIANGLE_EDGE_DESIGNATOR(edge_index, reversed) (((edge_index) & TRIANGLE_EDGE_DESIGNATOR_INDEX_MASK) | ((reversed) ? LONG_MIN : 0))
#define TRIANGLE_EDGE_DESIGNATOR_INDEX(designator) ((designator) & TRIANGLE_EDGE_DESIGNATOR_INDEX_MASK)
#define TRIANGLE_EDGE_DESIGNATOR_REVERSED(designator) (((designator) & LONG_MIN) != 0)

#define TRIANGLE_PLANE_DESIGNATOR_INDEX_MASK 0x7FFFFFFFUL
#define TRIANGLE_PLANE_DESIGNATOR(plane_index, reversed) (((plane_index) & TRIANGLE_PLANE_DESIGNATOR_INDEX_MASK) | ((reversed) ? LONG_MIN : 0))
#define TRIANGLE_PLANE_DESIGNATOR_INDEX(designator) ((unsigned long)(designator) & TRIANGLE_PLANE_DESIGNATOR_INDEX_MASK)
#define TRIANGLE_PLANE_DESIGNATOR_REVERSED(designator) (((designator) & LONG_MIN) != 0)

/* ---------- forward declarations */

class error_report_state;
class intermediate_geometry;
union real_argb_color;

/* ---------- types */

struct connected_geometry_load_parameters
{
	unsigned long flags;
	long forced_geometry_classification;
};

struct connected_geometry_process_parameters
{
	unsigned long flags;

	/* welding of points and of vertices */
	real point_precise_position_tolerance;
	real point_coarse_position_tolerance;
	real point_node_weight_tolerance;
	real vertex_texcoord_tolerances[2];
	real vertex_normal_tolerance;

	/* tangent space */
	real triangle_tangent_space_tolerance;
	real vertex_tangent_space_tolerance;

	/* planes */
	long plane_builder_flags;
	real tiny_geometry_size;
	real tiny_add_point_distance_tolerance;
	real tiny_move_point_distance_tolerance;
	real large_geometry_size;
	real large_add_point_distance_tolerance;
	real large_move_point_distance_tolerance;
	real add_triangle_normal_angle_tolerance;
	real merge_plane_normal_angle_tolerance;
	real merge_plane_tolerance_scale;
	real node_weight_epsilon;
};

struct connected_geometry_summary
{
	long material_count;
	long node_count;
	long marker_count;
	long vertex_count;
	long point_count;
	long triangle_count;
	long region_count;
	long permutation_count;
	long LOD_count;
};

struct connected_permutation
{
	wchar_t name[32];
	array_template<long> section_indices;
	long LOD_section_indices[MAXIMUM_LOD_SECTIONS_PER_CONNECTED_PERMUTATION];
};

struct connected_region
{
	wchar_t name[32];
	array_template<connected_permutation> permutations;
};

struct connected_material_property
{
	word property_type;
	short property_integer_value;
	real property_real_value;
};

struct connected_material
{
	long type;
	unsigned long flags;
	long texcoord_usage;
	long breakable_surface_index;
	real_vector3d conveyor_u;
	real_vector3d conveyor_v;
	long plane_designator; /* of a transparent material that is separated by plane */
	wchar_t name[32];
	long shader_group_tag;
	wchar_t shader_tag_path[256];
	long material_permutation_index;
	array_template<connected_material_property> properties;

	/* the first material of 3ds Max that this one comes from */
	long original_parsed_intermediate_material_index;
	wchar_t original_material_name[256];
	wchar_t original_shader_name[256];
};

struct connected_material_tangent_space_info
{
	long type;
	long texcoord_index;
	bool discard_texcoord;
};

struct connected_node
{
	wchar_t name[32];
	long parent_node_index;
	long first_child_node_index;
	long next_sibling_node_index;
	long import_node_index;
	real_orientation default_orientation;
	real_matrix4x3 default_transformation_from_root;
};

struct connected_marker
{
	wchar_t name[32];
	wchar_t jms_filename[256];
	long region_index;
	long permutation_index;
	long node_index;
	real_orientation orientation;
};

struct connected_environment_object_palette_entry
{
	wchar_t name[256];
};

struct connected_environment_object
{
	wchar_t name[32];
	real_orientation orientation;
	long xref_path_index;
	long unique_identifier;
	long object_definition_tag;
	wchar_t object_name[32];
};

struct connected_point
{
	long section_index;
	real_point3d position;
	long node_indices[MAXIMUM_NODE_INDICES_PER_CONNECTED_POINT];
	real node_weights[MAXIMUM_NODE_INDICES_PER_CONNECTED_POINT];
	bool precise;
	array_template<long> associated_vertex_indices;
	array_template<long> adjacent_edge_designators; /* POINT_EDGE_DESIGNATOR */
};

struct connected_vertex_tangent_space
{
	long tangent_space_type;
	long texcoord_index;
	real_vector3d binormal;
	real_vector3d tangent;
};

struct connected_vertex
{
	long section_index;
	long material_index;
	long point_index;
	real_point2d texcoords[MAXIMUM_TEXCOORDS_PER_CONNECTED_VERTEX];
	bool precise;
	array_template<long> associated_triangle_designators; /* VERTEX_TRIANGLE_DESIGNATOR */
	real_vector3d normal;
	connected_vertex_tangent_space tangent_spaces[MAXIMUM_TANGENT_SPACES_PER_CONNECTED_GEOMETRY];
};

struct connected_edge
{
	long section_index;
	long point_indices[2];
	array_template<long> adjacent_triangle_designators; /* EDGE_TRIANGLE_DESIGNATOR */
};

struct connected_triangle
{
	long section_index;
	long subsection_index;
	long most_influential_node_index;
	long material_index;
	long vertex_indices[k_vertices_per_triangle_count];
	long edge_designators[k_edges_per_triangle_count]; /* TRIANGLE_EDGE_DESIGNATOR */
	long plane_designator; /* TRIANGLE_PLANE_DESIGNATOR */
};

struct connected_plane
{
	real_plane3d plane;
};

struct connected_section
{
	wchar_t name[256];
	wchar_t intermediate_material_name[256];
	array_template<s_file_reference> jms_files;
	bool empty;
	long region_index;
	long permutation_index;
	long highest_LOD_index;
	long node_index;
	long most_influential_node_index;
	long desired_geometry_classification;
	long geometry_classification;
	unsigned long valid_LOD_flags;
	long subsection_count;
	long first_point_index;
	long point_count;
	long first_vertex_index;
	long vertex_count;
	long first_edge_index;
	long edge_count;
	long first_triangle_index;
	long triangle_count;

	/* until build() */
	array_template<connected_point> temp_points;
	array_template<connected_vertex> temp_vertices;
	array_template<connected_triangle> temp_triangles;
};

struct connected_vertex_edge
{
	long vertex0_index;
	long vertex1_index;
};

struct parsed_intermediate_material
{
	array_template<long> section_indices;
	long connected_material_index;
	bool parse_success;
	long type;
	long desired_geometry_classification;
	long texcoord_usage;
	unsigned long flags;
	wchar_t region_name[32];
	wchar_t permutation_name[32];
	long highest_LOD_index;
	long material_permutation_index;
	array_template<connected_material_property> properties;
	wchar_t parsed_material_name[256];
	wchar_t parsed_shader_name[256];
	wchar_t original_material_name[256];
	wchar_t original_shader_name[256];
};

struct shader_collection
{
	wchar_t name[32];
	wchar_t directory[256];
	bool named_collection;
	bool invalid_directory;
	bool invalid_directory_warn_on_use;
	bool index_was_cached;
	void *tag_file_index;
};

class connected_geometry
{
	friend class connected_breakable_surface_builder;
	friend class connected_centroid_builder;
	friend class connected_conveyor_surface_builder;
	friend class connected_edge_builder;
	friend class connected_plane_builder;
	friend class connected_point_welder;
	friend class connected_seam_sealer_remover;
	friend class connected_segment_finder;
	friend class connected_tangent_space_builder;
	friend class connected_vertex_welder;

public:
	/* ---------- prototypes/CONNECTED_GEOMETRY.CPP */

	connected_geometry(void);
	~connected_geometry(void);

	void setup(wchar_t const *name, wchar_t const *tag_path, real_orientation const *orientation_to_model_space, error_report_state *error_state, unsigned long parameter_flags);
	bool process(connected_geometry_process_parameters const *parameters);
	bool organize(long organize_flags, array_template<long> *point_remap_table, array_template<long> *vertex_remap_table, array_template<long> *edge_remap_table, array_template<long> *triangle_remap_table);

	void divide_section_into_clusters(long section_index, long region_count, long cluster_count);
	void name_region_recursive(long region_index, wchar_t const *name);
	bool create_rendered_sky_geometry(long section_index);
	bool split_triangle_by_plane(long triangle_index, real_plane3d const *plane, real epsilon);

	void update_point_associated_section_indices(long point_index);
	void update_triangle_associated_section_indices(long triangle_index);

	bool check_designator_reference_exists(array_template<long> const *designators, long designator_primary_index_mask, long reference_index) const;
	bool check_designators_are_valid(array_template<long> const *designators, long designator_primary_index_range, long designator_secondary_index_bits, long designator_secondary_index_range, long designator_has_flag) const;
	bool check_index_reference_exists(array_template<long> const *indices, long reference_index) const;
	bool check_indices_are_valid(array_template<long> const *indices, long index_range, bool check_for_duplicates) const;
	long remap_designator(long designator, long designator_primary_index_mask, array_template<long> const *remap_table) const;
	void remap_index_array(array_template<long> *indices, array_template<long> const *remap_table) const;
	void remap_designator_array(array_template<long> *designators, long designator_primary_index_mask, array_template<long> const *remap_table) const;

	bool error_add_point(long report_index, error_report_state *error_state, long point_index, real radius, real_argb_color const *color) const;
	bool error_add_vertex(long report_index, error_report_state *error_state, long vertex_index, real radius, real_argb_color const *color) const;
	bool error_add_edge(long report_index, error_report_state *error_state, long edge_index, real_argb_color const *color) const;
	bool error_add_triangle(long report_index, error_report_state *error_state, long triangle_index, real_argb_color const *color, bool outline) const;
	bool error_add_plane_triangles(long report_index, error_report_state *error_state, long plane_index, real_argb_color const *color, bool outline) const;

	void report_summary(connected_geometry_summary *summary) const;
	void assert_geometry_is_valid(void) const;
	void assert_meta_info_is_valid(void) const;
	void assert_regions_are_valid(void) const;
	void assert_materials_are_valid(void) const;
	void assert_nodes_are_valid(void) const;
	void assert_markers_are_valid(void) const;
	void assert_sections_are_valid(void) const;
	void assert_points_are_valid(void) const;
	void assert_vertices_are_valid(void) const;
	void assert_edges_are_valid(void) const;
	void assert_triangles_are_valid(void) const;
	void assert_planes_are_valid(void) const;
	void assert_section_status_relation_is_valid(void) const;
	void assert_point_is_valid(long point_index) const;

	/* ---------- prototypes/CONNECTED_GEOMETRY_BUILD.CPP */

	bool add_intermediate_geometry(intermediate_geometry const *intermediate_geometry, connected_geometry_load_parameters const *parameters);
	bool build(void);

	/* ---------- prototypes/CONNECTED_GEOMETRY_SHADER.CPP */

	bool locate_shader(wchar_t const *shader_name, s_file_reference const *referring_file, long *out_shader_tag_group, wchar_t *out_shader_path);

private:
	/* ---------- prototypes/CONNECTED_GEOMETRY.CPP */

	void reapply_geometry_classifications(void);
	void remove_duplicate_markers(void);
	void mark_precise_geometry(void);
	void point_mash_node_weighting(connected_point *point, long rigid_node_index, long nodes_per_point) const;
	bool transform_points_node_relative(void);
	bool remove_degenerate_triangles(bool report_only);
	void compute_world_bounds(void);
	connected_material_tangent_space_info const *material_get_tangent_space(long material_index, long tangent_space_index) const;

	long add_region(wchar_t const *region_name);
	long get_region(wchar_t const *region_name, bool create, bool *created);
	long region_add_permutation(long region_index, wchar_t const *permutation_name);
	long region_get_permutation(long region_index, wchar_t const *permutation_name, bool create, bool *created);
	long add_material(long type, unsigned long flags, long texcoord_usage, wchar_t const *name, long shader_group_tag, wchar_t const *shader_path, long permutation_index, array_template<connected_material_property> const *properties);
	long get_material(long type, unsigned long flags, long texcoord_usage, wchar_t const *name, long shader_group_tag, wchar_t const *shader_path, long permutation_index, array_template<connected_material_property> const *properties, bool create, bool *created);
	long add_section(long region_index, long permutation_index, long highest_LOD_index, long node_index);
	long get_section(long region_index, long permutation_index, long highest_LOD_index, long node_index, bool create, bool *created);
	long duplicate_section(long section_index, wchar_t const *name);
	long section_add_jms_file(long section_index, s_file_reference const *file);
	long section_get_jms_file(long section_index, s_file_reference const *file, bool create, bool *created);

	void interpolate_vertex(long new_vertex_index, long vertex0_index, long vertex1_index, real t);
	bool split_edge_by_plane(long edge_index, real_plane3d const *plane, real epsilon);
	bool point_on_all_edge_planes(real_point3d const *point, long edge_index);
	bool force_point_on_all_edge_planes(real_point3d *point, long edge_index);
	void update_point_edge(long point_index, long old_edge_index, long edge_endpoint, long new_edge_index);
	void update_edge_triangle(long edge_index, long old_triangle_index, long triangle_edge_index, bool triangle_edge_reversed, long new_triangle_index);
	void update_vertex_triangle(long vertex_index, long old_triangle_index, long triangle_vertex_index, long new_triangle_index);
	long find_or_add_edge(long first_edge_index, long &edge_count, long point0_index, long point1_index, bool *added);
	long find_or_add_vertex(long first_vertex_index, array_template<connected_vertex_edge> &vertex_edges, long vertex0_index, long vertex1_index, bool *added);

	real compute_triangle_area(long triangle_index) const;
	long compute_point_section_index(long point_index) const;
	long compute_vertex_section_index(long vertex_index) const;
	long compute_vertex_material_index(long vertex_index) const;
	long compute_edge_section_index(long edge_index) const;

	void remove_section_status_relation(unsigned long status_flags);
	void reorganize_section_status_relation(unsigned long status_flags, array_template<long> *point_remap_table, array_template<long> *vertex_remap_table, array_template<long> *edge_remap_table, array_template<long> *triangle_remap_table);

	static bool compare_longs(long const *a, long const *b, void const *data);
	static bool compare_points_by_section(connected_point const *a, connected_point const *b, void const *_this);
	static bool compare_vertices_by_section(connected_vertex const *a, connected_vertex const *b, void const *_this);
	static bool compare_edges_by_section(connected_edge const *a, connected_edge const *b, void const *_this);
	static bool compare_triangles_by_section(connected_triangle const *a, connected_triangle const *b, void const *_this);
	static bool compare_triangle_indices_by_transparent_material(long const *a, long const *b, void const *_this);
	static bool compare_triangle_designators_by_section(long const *a, long const *b, void const *_this);
	static bool compare_triangle_designators_by_material(long const *a, long const *b, void const *_this);

	void copy_material_data(connected_material *dest, connected_material const *src) const;
	void copy_section_data(connected_section *dest, connected_section const *src) const;
	void copy_point_data(connected_point *dest, connected_point const *src) const;
	void copy_vertex_data(connected_vertex *dest, connected_vertex const *src) const;
	void copy_edge_data(connected_edge *dest, connected_edge const *src) const;
	void copy_triangle_data(connected_triangle *dest, connected_triangle const *src) const;
	void move_point(connected_point *dest, connected_point *src) const;
	void move_vertex(connected_vertex *dest, connected_vertex *src) const;
	void move_edge(connected_edge *dest, connected_edge *src) const;
	void move_triangle(connected_triangle *dest, connected_triangle *src) const;

	void connect_triangle_to_vertex(long triangle_designator, long from_vertex_index, long to_vertex_index);
	void merge_point(long from_point_index, long to_point_index);
	void merge_vertex(long from_vertex_index, long to_vertex_index);
	bool compare_node_weighting(long const *const node_indices_a, real const *const node_weights_a, long const *const node_indices_b, real const *const node_weights_b, real epsilon) const;
	long weld_point(long from_point_index, long to_point_index);
	void weld_point_edges(long point_index);
	void remove_triangle(long triangle_index, long triangle_vertex, bool remove_unused_vertices, bool update_section_indices);

	bool delete_point_vertex_index(long point_index, long vertex_index);
	bool delete_point_edge_designator(long point_index, long edge_designator);
	bool delete_vertex_triangle_designator(long vertex_index, long triangle_designator);
	bool delete_edge_triangle_designator(long edge_index, long triangle_designator);

	void mark_point_as_discarded(long point_index);
	void mark_vertex_as_discarded(long vertex_index);
	void mark_edge_as_discarded(long edge_index);
	void mark_triangle_as_discarded(long triangle_index);
	bool is_point_discarded(long point_index) const;
	bool is_vertex_discarded(long vertex_index) const;
	bool is_edge_discarded(long edge_index) const;
	bool is_triangle_discarded(long triangle_index) const;
	void flush_discarded_geometry(void);
	void flush_discarded_points(array_template<long> *point_remap_indices);
	void flush_discarded_vertices(array_template<long> *vertex_remap_indices);
	void flush_discarded_edges(array_template<long> *edge_remap_indices);
	void flush_discarded_triangles(array_template<long> *triangle_remap_indices);
	void remap_discarded_points(array_template<long> const *point_remap_indices);
	void remap_discarded_vertices(array_template<long> const *vertex_remap_indices);
	void remap_discarded_edges(array_template<long> const *edge_remap_indices);
	void remap_discarded_triangles(array_template<long> const *triangle_remap_indices);

	void invalidate_world_bounds(void);
	void update_vertex_associated_indices(long vertex_index);

	/* ---------- prototypes/CONNECTED_GEOMETRY_BUILD.CPP */

	static bool compare_regions(connected_region const *a, connected_region const *b, void const *data);
	static bool compare_sections(connected_section const *a, connected_section const *b, void const *data);
	long find_triangle_node_index(long const *point_node_indices);
	bool section_apply_geometry_classification(long section_index);
	void apply_orientation_to_model_space(void);
	void section_merge_temporary_geometry(long section_index);

	void munge_legacy_shader_name(wchar_t *material_name, wchar_t *shader_name) const;
	long parse_intermediate_material_type(wchar_t const *original_name, wchar_t *name, bool name_is_material) const;
	void parse_intermediate_material_properties(wchar_t const *original_name, wchar_t *name, bool name_is_material, array_template<connected_material_property> *properties) const;
	bool parse_intermediate_material_flag(wchar_t *ptr, unsigned long *flags) const;
	unsigned long parse_intermediate_material_flags(wchar_t *name) const;
	void copy_parsed_name(wchar_t *parsed_name, wchar_t *out_name, long out_name_size) const;
	bool parse_intermediate_material_name(wchar_t const *material_name, wchar_t const *shader_name, bool parse_region_and_permutation, bool use_default_region_and_permutation, parsed_intermediate_material *out_material) const;
	unsigned long compute_material_flags(long material_type, long parsed_flags, wchar_t const *material_name, wchar_t const *shader_name, bool silent, bool has_shader, bool shader_is_transparent) const;

	bool add_intermediate_materials(intermediate_geometry const *intermediate_geometry);
	bool create_materials(intermediate_geometry const *intermediate_geometry);
	bool create_sections(intermediate_geometry const *intermediate_geometry);
	long create_section(intermediate_geometry const *intermediate_geometry, long material_index, long region_index, long permutation_index, long node_index);
	bool add_intermediate_nodes(intermediate_geometry const *intermediate_geometry);
	bool add_intermediate_markers(intermediate_geometry const *intermediate_geometry);
	bool add_environment_objects(intermediate_geometry const *intermediate_geometry);
	bool add_intermediate_vertices_and_triangles(intermediate_geometry const *intermediate_geometry);

	/* ---------- prototypes/CONNECTED_GEOMETRY_SHADER.CPP */

	void load_shader_collections(s_file_reference const *referring_file);
	void delete_shader_collections(void);
	bool prepare_shader_collection(long collection_index);
	long find_shader_in_collection(long collection_index, wchar_t const *shader_name, long *out_shader_tag_group, wchar_t *out_shader_path);
	void ensure_valid_shaders(void);
	bool ensure_valid_shader(connected_material *material);

public:
	wchar_t name[256];
	wchar_t tag_path[256];
	error_report_state *error_state;
	unsigned long status_flags;
	unsigned long parameter_flags;

	/* counted by intermediate_geometry_import_jms() */
	long intermediate_geometry_count;
	long intermediate_geometry_failed_count;

	unsigned long load_parameter_flags;
	long forced_geometry_classification;

	array_template<connected_region> regions;
	array_template<connected_material> materials;
	array_template<connected_node> nodes;
	array_template<connected_marker> markers;
	array_template<connected_environment_object_palette_entry> environment_object_palette;
	array_template<connected_environment_object> environment_objects;
	array_template<connected_section> sections;
	long breakable_surface_count;
	array_template<connected_point> points;
	array_template<connected_vertex> vertices;
	array_template<connected_edge> edges;
	array_template<connected_triangle> triangles;
	array_template<connected_plane> planes;
	real_rectangle3d world_bounds;
	real_orientation orientation_to_model_space;

	/* bit vectors, empty as long as nothing is discarded */
	array_template<unsigned long> discarded_point_flags;
	array_template<unsigned long> discarded_vertex_flags;
	array_template<unsigned long> discarded_edge_flags;
	array_template<unsigned long> discarded_triangle_flags;

	array_template<parsed_intermediate_material> parsed_intermediate_materials;
	bool shader_collections_initialized;
	array_template<shader_collection> shader_collections;
};

/* ---------- inline code */

inline void connected_geometry::update_vertex_associated_indices(long vertex_index)
{
	connected_vertex *vertex = vertices.get_element(vertex_index);

	vertex->section_index = compute_vertex_section_index(vertex_index);
	vertex->material_index = compute_vertex_material_index(vertex_index);
}

#endif // __CONNECTED_GEOMETRY_H__
