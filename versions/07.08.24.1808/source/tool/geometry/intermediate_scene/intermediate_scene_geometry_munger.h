#ifndef __INTERMEDIATE_SCENE_GEOMETRY_MUNGER_H__
#define __INTERMEDIATE_SCENE_GEOMETRY_MUNGER_H__
#pragma once

/* ---------- headers */

#include "math/real_math.h"
#include "memory/array.h"

/* ---------- types */

class intermediate_geometry;
class intermediate_scene;

/* Adds objects of a scene to an intermediate geometry. */
class intermediate_scene_geometry_munger
{
public:
	intermediate_scene_geometry_munger(intermediate_scene const *scene, intermediate_geometry *geometry);

	long add_node(real_orientation const *orientation, wchar_t const *name, long parent_node_index);
	long add_object_node(long object_index, wchar_t const *name, long parent_node_index);
	long add_marker(long object_index, wchar_t const *name, long node_index);
	long add_instance(long object_index, wchar_t const *name);
	/* a mesh becomes triangles or a convex shape */
	bool add_object(long object_index, wchar_t const *name, long node_index, bool triangles);

private:
	long add_sphere(long object_index, wchar_t const *name, long node_index);
	long add_capsule(long object_index, wchar_t const *name, long node_index);
	long add_box(long object_index, wchar_t const *name, long node_index);
	bool add_mesh(long object_index, wchar_t const *name, long node_index);
	long add_convex_shape(long object_index, wchar_t const *name, long node_index);

	void compute_node_relative_orientation(long node_index, real_orientation const *orientation, real_orientation *result) const;
	long get_instance_path_index(long definition_index);
	long get_known_instance_path_index(long definition_index) const; /* the name is a guess */
	long get_material_index(long material_index, wchar_t const *name, bool *warn_about_missing_material);

	intermediate_scene const *scene;
	intermediate_geometry *geometry;
	array_template<long> instance_path_indices;   /* of each definition of the scene, NONE until it is used */
	array_template<long> material_indices;        /* of each material of the scene; the first element is that of no material */
};

#endif // __INTERMEDIATE_SCENE_GEOMETRY_MUNGER_H__
