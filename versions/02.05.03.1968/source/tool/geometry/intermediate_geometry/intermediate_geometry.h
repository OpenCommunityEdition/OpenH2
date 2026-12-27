#ifndef __INTERMEDIATE_GEOMETRY_H__
#define __INTERMEDIATE_GEOMETRY_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"
#include "memory/array.h"
#include "tag_files/files.h"

/* ---------- constants */

enum
{
	MAXIMUM_INTERMEDIATE_NAME_LENGTH = 32,
	MAXIMUM_INTERMEDIATE_PATH_LENGTH = 256,
	MAXIMUM_INTERMEDIATE_PARSE_ERROR_LENGTH = 512,

	MAXIMUM_NODES_PER_INTERMEDIATE_VERTEX = 4,
	MAXIMUM_TEXCOORDS_PER_INTERMEDIATE_VERTEX = 4,
	NUMBER_OF_VERTICES_PER_INTERMEDIATE_TRIANGLE = 3,
};

enum
{
	_intermediate_geometry_nodes_only_bit,
	NUMBER_OF_INTERMEDIATE_GEOMETRY_FLAGS,
};

/* ---------- types */

class connected_geometry;
class error_report_state;
struct connected_geometry_load_parameters;
struct tag_block;

struct intermediate_material
{
	char name[MAXIMUM_INTERMEDIATE_PATH_LENGTH];
	char shader_name[MAXIMUM_INTERMEDIATE_PATH_LENGTH];
	char unknown_200[MAXIMUM_INTERMEDIATE_PATH_LENGTH];
};

struct intermediate_node
{
	char name[MAXIMUM_INTERMEDIATE_NAME_LENGTH];
	long parent_node_index;
	long first_child_node_index;
	long next_sibling_node_index;
	long original_node_index;
	real_orientation orientation;
};

struct intermediate_marker
{
	char name[MAXIMUM_INTERMEDIATE_NAME_LENGTH];
	long node_index;
	real_orientation orientation; // the scale is the radius
};

struct intermediate_instance_path
{
	char path[MAXIMUM_INTERMEDIATE_PATH_LENGTH];
};

struct intermediate_instance_marker
{
	char name[MAXIMUM_INTERMEDIATE_NAME_LENGTH];
	long path_index;
	long unique_identifier;
	real_orientation orientation;
};

struct intermediate_vertex
{
	real_point3d position;
	long node_indices[MAXIMUM_NODES_PER_INTERMEDIATE_VERTEX];
	real node_weights[MAXIMUM_NODES_PER_INTERMEDIATE_VERTEX];
	real_vector3d normal;
	real_point2d texcoords[MAXIMUM_TEXCOORDS_PER_INTERMEDIATE_VERTEX];
};

struct intermediate_triangle
{
	long material_index;
	long vertex_indices[NUMBER_OF_VERTICES_PER_INTERMEDIATE_TRIANGLE];
};

struct intermediate_sphere
{
	char name[MAXIMUM_INTERMEDIATE_NAME_LENGTH];
	long node_index;
	long material_index;
	real_orientation orientation;
	real radius;
};

struct intermediate_box
{
	char name[MAXIMUM_INTERMEDIATE_NAME_LENGTH];
	long node_index;
	long material_index;
	real_orientation orientation;
	real width;
	real length;
	real height;
};

struct intermediate_capsule
{
	char name[MAXIMUM_INTERMEDIATE_NAME_LENGTH];
	long node_index;
	long material_index;
	real_orientation orientation;
	real height;
	real radius;
};

struct intermediate_convex_shape
{
	char name[MAXIMUM_INTERMEDIATE_NAME_LENGTH];
	long node_index;
	long material_index;
	real_orientation orientation;
	array_template<real_point3d> points;
};

/* No tool reads the limits of the constraints. Going by the number and the types of the values, those of the ragdoll and those of the hinge look exchanged. */
struct intermediate_ragdoll_constraint
{
	long node_index_a;
	long node_index_b;
	real_orientation orientation_a;
	real_orientation orientation_b;
	long is_limited;
	real friction_limit;
	real minimum_angle;
	real maximum_angle;
};

struct intermediate_hinge_constraint
{
	long node_index_a;
	long node_index_b;
	real_orientation orientation_a;
	real_orientation orientation_b;
	real minimum_twist;
	real maximum_twist;
	real minimum_cone;
	real maximum_cone;
	real minimum_plane;
	real maximum_plane;
};

struct intermediate_node_influence
{
	long node_index;
	real node_weight;
};

struct intermediate_geometry_format
{
	bool worldspace_nodes;
	bool unknown_1;
};

class intermediate_geometry
{
public:
	intermediate_geometry(error_report_state *error_state, unsigned long flags);
	~intermediate_geometry();

	bool parse_jms(file_reference *file);

	char name[MAXIMUM_INTERMEDIATE_PATH_LENGTH];
	file_reference file;

	array_template<intermediate_material> materials;
	array_template<intermediate_node> nodes;
	array_template<intermediate_marker> markers;
	array_template<intermediate_instance_path> instance_paths;
	array_template<intermediate_instance_marker> instance_markers;
	array_template<intermediate_vertex> vertices;
	array_template<intermediate_triangle> triangles;
	array_template<intermediate_sphere> spheres;
	array_template<intermediate_box> boxes;
	array_template<intermediate_capsule> capsules;
	array_template<intermediate_convex_shape> convex_shapes;
	array_template<intermediate_ragdoll_constraint> ragdoll_constraints;
	array_template<intermediate_hinge_constraint> hinge_constraints;

	unsigned long node_checksum;

private:
	void fix_nodes();
	void fix_orientations();
	void remap_marker_node_indices(array_template<long> const *node_remap);
	void remap_vertex_node_indices(array_template<long> const *node_remap);
	void fix_markers();
	void fix_materials();
	void fix_vertices();
	void fix_vertex_nodes(long vertex_index, long *out_invalid_node_index_count, long *out_invalid_node_weight_count, long *out_worldspace_attached_count);
	void fix_triangles();
	static bool compare_node_influences_by_weight(intermediate_node_influence const *a, intermediate_node_influence const *b, void const *data);
	void assert_is_valid() const;

	bool parse();
	bool parse_version();
	bool parse_nodes();
	bool parse_materials();
	bool parse_markers();
	bool parse_instance_paths();
	bool parse_instance_markers();
	bool parse_regions();
	bool parse_vertices();
	bool parse_triangles();
	bool parse_integer(long *result);
	bool parse_count(char const *type_string, long *result);
	bool parse_real(real *result);
	bool parse_real_vector3d(real_vector3d *result);
	bool parse_real_point3d(real_point3d *result);
	bool parse_real_orientation(real_orientation *result);
	bool parse_real_texcoord(real_point2d *result);
	void parse_string_begin(char *string);
	bool parse_string(char *result, long length);
	bool parse_spheres();
	bool parse_boxes();
	bool parse_capsules();
	bool parse_convex_shapes();
	bool parse_hinge_constraints();
	bool parse_ragdoll_constraints();

	intermediate_geometry_format format;
	long version;
	unsigned long flags;
	error_report_state *error_state;
	char *parse_string_ptr;
	bool parse_success;
	char parse_error[MAXIMUM_INTERMEDIATE_PARSE_ERROR_LENGTH];
};

/* ---------- prototypes */

long intermediate_geometry_load_directory(file_reference const *directory, connected_geometry *geometry, bool verbose, connected_geometry_load_parameters const *parameters, tag_block *import_info);

#endif // __INTERMEDIATE_GEOMETRY_H__
