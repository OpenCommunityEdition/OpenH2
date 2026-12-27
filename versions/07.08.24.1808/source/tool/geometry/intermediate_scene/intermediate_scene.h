#ifndef __INTERMEDIATE_SCENE_H__
#define __INTERMEDIATE_SCENE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "memory/array.h"

/* ---------- constants */

enum
{
	k_intermediate_scene_first_version = 1,
	k_intermediate_scene_uniform_scale_version,   /* before it an orientation has three scales */
	k_intermediate_scene_current_version = k_intermediate_scene_uniform_scale_version,

	k_maximum_intermediate_string_size = 256,
	k_maximum_intermediate_scene_nodes_per_vertex = 4,
	k_maximum_intermediate_scene_texcoords_per_vertex = 4,
	k_intermediate_scene_vertices_per_triangle = 3,

	k_intermediate_object_inheritance_flags_count = 0
};

enum
{
	_intermediate_object_type_node = 0,
	_intermediate_object_type_sphere,
	_intermediate_object_type_pill,
	_intermediate_object_type_box,
	_intermediate_object_type_mesh,
	k_intermediate_object_type_count
};

/* ---------- types */

struct s_file_reference;

struct intermediate_scene_material
{
	wchar_t shader[k_maximum_intermediate_string_size];
	wchar_t name[k_maximum_intermediate_string_size];
};

/* Where a definition or an instance is: the array of its type and the index in it. Two types in 2007; their names are guesses. */
struct intermediate_definition_reference
{
	long type;
	long index;
};

struct intermediate_instance_reference
{
	long type;
	long index;
};

/* What several instances of a scene can share. */
struct intermediate_object_definition
{
	long type;
	wchar_t remote_reference_path[k_maximum_intermediate_string_size];
	wchar_t remote_reference_name[k_maximum_intermediate_string_size];
	array_template<long> instance_indices;
};

struct intermediate_sphere_definition : public intermediate_object_definition
{
	real radius;
	long material_index;
};

struct intermediate_pill_definition : public intermediate_object_definition
{
	real height;
	real radius;
	long material_index;
};

struct intermediate_box_definition : public intermediate_object_definition
{
	real_vector3d half_extents;
	long material_index;
};

struct intermediate_mesh_vertex
{
	real_point3d position;
	real_vector3d normal;
	long node_indices[k_maximum_intermediate_scene_nodes_per_vertex];
	real node_weights[k_maximum_intermediate_scene_nodes_per_vertex];
	real_point2d texcoords[k_maximum_intermediate_scene_texcoords_per_vertex];
};

struct intermediate_mesh_triangle
{
	long vertex_indices[k_intermediate_scene_vertices_per_triangle];
	long material_index;
};

struct intermediate_mesh_definition : public intermediate_object_definition
{
	long node_count;
	array_template<intermediate_mesh_vertex> vertices;
	array_template<intermediate_mesh_triangle> triangles;
};

struct intermediate_object_instance
{
	wchar_t name[k_maximum_intermediate_string_size];
	long type;
	long identifier;
	long definition_index;
	long parent_instance_index;
	array_template<long> child_instance_indices;
	unsigned long inheritance_flags;
	real_orientation object_parent_relative_orientation;
	real_orientation object_world_relative_orientation;
	real_orientation geometry_object_relative_orientation;
	real_orientation geometry_world_relative_orientation;
};

struct intermediate_mesh_instance : public intermediate_object_instance
{
	array_template<long> node_instance_indices;
};

/* The objects of a scene of a modelling program, as its exporter writes them. */
class intermediate_scene
{
public:
	intermediate_scene();

	bool parse(s_file_reference const *file);
	bool parse_text(unsigned long ass_size, wchar_t *ass);
	bool parse_binary(unsigned long size, void const *data);
	bool remove_scales();

	intermediate_object_definition const *get_definition(long definition_index) const;
	intermediate_object_instance const *get_instance(long instance_index) const;
	intermediate_sphere_definition const *get_sphere_definition(intermediate_object_definition const *definition) const;
	intermediate_pill_definition const *get_pill_definition(intermediate_object_definition const *definition) const;
	intermediate_box_definition const *get_box_definition(intermediate_object_definition const *definition) const;
	intermediate_mesh_definition const *get_mesh_definition(intermediate_object_definition const *definition) const;
	intermediate_mesh_instance const *get_mesh_instance(intermediate_object_instance const *instance) const;
	long get_definition_count() const;
	long get_instance_count() const;

	intermediate_object_definition *get_definition(long definition_index)
	{
		return const_cast<intermediate_object_definition *>(static_cast<intermediate_scene const *>(this)->get_definition(definition_index));
	}

	intermediate_object_instance *get_instance(long instance_index)
	{
		return const_cast<intermediate_object_instance *>(static_cast<intermediate_scene const *>(this)->get_instance(instance_index));
	}

	bool assert_valid();

	long version;
	wchar_t source_name[k_maximum_intermediate_string_size];
	wchar_t source_version[k_maximum_intermediate_string_size];
	wchar_t owner_user[k_maximum_intermediate_string_size];
	wchar_t owner_machine[k_maximum_intermediate_string_size];
	array_template<intermediate_scene_material> materials;
	array_template<intermediate_definition_reference> definition_references;
	array_template<intermediate_instance_reference> instance_references;
	array_template<intermediate_object_definition> object_definitions;
	array_template<intermediate_sphere_definition> sphere_definitions;
	array_template<intermediate_pill_definition> pill_definitions;
	array_template<intermediate_box_definition> box_definitions;
	array_template<intermediate_mesh_definition> mesh_definitions;
	array_template<intermediate_object_instance> object_instances;
	array_template<intermediate_mesh_instance> mesh_instances;

private:
	long create_scaled_definition(long definition_index, real scale);
	void assert_valid_definition(long definition_index);
	void assert_valid_instance(long instance_index);
};

#endif // __INTERMEDIATE_SCENE_H__
