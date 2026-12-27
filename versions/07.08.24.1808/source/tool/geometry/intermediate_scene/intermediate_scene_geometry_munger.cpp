/* ---------- headers */

#include "cseries/cseries.h"
#include "architect/h2alang/h2alang.h"
#include "cseries/cseries_errors.h"
#include "math/real_math.h"
#include "memory/array.h"
#include "tool/geometry/intermediate_geometry/intermediate_geometry.h"
#include "tool/geometry/intermediate_scene/intermediate_scene.h"
#include "tool/geometry/intermediate_scene/intermediate_scene_geometry_munger.h"

#include <wchar.h>

/* ---------- constants */

#define THIS_FILE ".\\geometry\\intermediate_scene\\intermediate_scene_geometry_munger.cpp"

#define MAXIMUM_MUNGED_COORDINATE 10000.0f
#define MAXIMUM_MUNGED_TEXCOORD 1000.0f

/* ---------- code */

intermediate_scene_geometry_munger::intermediate_scene_geometry_munger(intermediate_scene const *scene, intermediate_geometry *geometry) :
	scene(scene),
	geometry(geometry)
{
	instance_path_indices.resize(0);
	material_indices.resize(0);
	instance_path_indices.resize_fill(this->scene->get_definition_count(), NONE);
	material_indices.resize_fill(this->scene->materials.count + 1, NONE);
}

long intermediate_scene_geometry_munger::add_node(real_orientation const *orientation, wchar_t const *name, long parent_node_index)
{
	long node_index = geometry->nodes.new_element_index();
	intermediate_node *node = geometry->nodes.get_element(node_index);

	csstrnzcpy(node->name, name, NUMBEROF(node->name));
	node->parent_node_index = NONE;
	node->first_child_node_index = NONE;
	node->next_sibling_node_index = NONE;
	node->original_node_index = NONE;
	node->orientation = *orientation;

	if (parent_node_index != NONE)
	{
		intermediate_node *parent_node = geometry->nodes.get_element(parent_node_index);

		node->parent_node_index = parent_node_index;
		node->next_sibling_node_index = parent_node->first_child_node_index;
		parent_node->first_child_node_index = node_index;
	}

	return node_index;
}

long intermediate_scene_geometry_munger::add_object_node(long object_index, wchar_t const *name, long parent_node_index)
{
	intermediate_object_instance const *instance = scene->get_instance(object_index);

	return add_node(&instance->object_world_relative_orientation, name, parent_node_index);
}

long intermediate_scene_geometry_munger::add_marker(long object_index, wchar_t const *name, long node_index)
{
	long marker_index = geometry->markers.new_element_index();
	intermediate_marker *marker = geometry->markers.get_element(marker_index);
	intermediate_object_instance const *instance = scene->get_instance(object_index);

	csstrnzcpy(marker->name, name, NUMBEROF(marker->name));
	marker->node_index = node_index;
	compute_node_relative_orientation(node_index, &instance->object_world_relative_orientation, &marker->orientation);

	return marker_index;
}

long intermediate_scene_geometry_munger::add_instance(long object_index, wchar_t const *name)
{
	long marker_index = geometry->instance_markers.new_element_index();
	intermediate_instance_marker *marker = geometry->instance_markers.get_element(marker_index);
	intermediate_object_instance const *instance = scene->get_instance(object_index);

	csstrnzcpy(marker->name, name, NUMBEROF(marker->name));
	marker->path_index = get_instance_path_index(instance->definition_index);
	marker->unique_identifier = instance->identifier;
	marker->orientation = instance->object_world_relative_orientation;

	return marker_index;
}

bool intermediate_scene_geometry_munger::add_object(long object_index, wchar_t const *name, long node_index, bool triangles)
{
	intermediate_object_instance const *instance = scene->get_instance(object_index);

	switch (instance->type)
	{
		case _intermediate_object_type_node:
			break;

		case _intermediate_object_type_sphere:
			add_sphere(object_index, name, node_index);
			break;

		case _intermediate_object_type_pill:
			add_capsule(object_index, name, node_index);
			break;

		case _intermediate_object_type_box:
			add_box(object_index, name, node_index);
			break;

		case _intermediate_object_type_mesh:
			if (triangles)
			{
				add_mesh(object_index, name, node_index);
			}
			else
			{
				add_convex_shape(object_index, name, node_index);
			}
			break;

		default:
			match_vassert(THIS_FILE, 152, false, csnzprintf(temporary, sizeof(temporary), "unhandled instance type #%d", instance->type));
			break;
	}

	return true;
}

bool intermediate_scene_geometry_munger::add_mesh(long object_index, wchar_t const *name, long node_index)
{
	intermediate_mesh_instance const *instance = scene->get_mesh_instance(scene->get_instance(object_index));
	intermediate_mesh_definition const *definition = scene->get_mesh_definition(scene->get_definition(instance->definition_index));
	long first_triangle_index = geometry->triangles.count;
	real_matrix4x3 geometry_world_relative_matrix;
	bool report_unspecified_material_flag = true;

	matrix4x3_from_orientation(&geometry_world_relative_matrix, &instance->geometry_world_relative_orientation);
	geometry->triangles.resize(geometry->triangles.count + definition->triangles.count);

	for (long triangle_index = 0; triangle_index < definition->triangles.count; triangle_index++)
	{
		intermediate_triangle *triangle = geometry->triangles.get_element(first_triangle_index + triangle_index);
		intermediate_mesh_triangle const *mesh_triangle = definition->triangles.get_element(triangle_index);

		triangle->material_index = get_material_index(mesh_triangle->material_index, name, &report_unspecified_material_flag);

		for (long index = 0; index < NUMBER_OF_VERTICES_PER_INTERMEDIATE_TRIANGLE; index++)
		{
			long vertex_index = geometry->vertices.new_element_index();
			intermediate_vertex *vertex = geometry->vertices.get_element(vertex_index);
			long mesh_vertex_index = mesh_triangle->vertex_indices[index];
			intermediate_mesh_vertex const *mesh_vertex = definition->vertices.get_element(mesh_vertex_index);

			matrix4x3_transform_point(&geometry_world_relative_matrix, &mesh_vertex->position, &vertex->position);
			vertex->position.x = PIN(vertex->position.x, -MAXIMUM_MUNGED_COORDINATE, MAXIMUM_MUNGED_COORDINATE);
			vertex->position.y = PIN(vertex->position.y, -MAXIMUM_MUNGED_COORDINATE, MAXIMUM_MUNGED_COORDINATE);
			vertex->position.z = PIN(vertex->position.z, -MAXIMUM_MUNGED_COORDINATE, MAXIMUM_MUNGED_COORDINATE);

			csmemset(vertex->node_indices, NONE, sizeof(vertex->node_indices));
			vertex->node_indices[0] = node_index;
			csmemset(vertex->node_weights, 0, sizeof(vertex->node_weights));
			vertex->node_weights[0] = 1.0f;

			matrix4x3_transform_normal(&geometry_world_relative_matrix, &mesh_vertex->normal, &vertex->normal);

			for (long texcoords_index = 0; texcoords_index < MAXIMUM_TEXCOORDS_PER_INTERMEDIATE_VERTEX; texcoords_index++)
			{
				vertex->texcoords[texcoords_index].x = PIN(mesh_vertex->texcoords[texcoords_index].x, -MAXIMUM_MUNGED_TEXCOORD, MAXIMUM_MUNGED_TEXCOORD);
				vertex->texcoords[texcoords_index].y = PIN(mesh_vertex->texcoords[texcoords_index].y, -MAXIMUM_MUNGED_TEXCOORD, MAXIMUM_MUNGED_TEXCOORD);
			}

			triangle->vertex_indices[index] = vertex_index;
		}
	}

	return true;
}

long intermediate_scene_geometry_munger::add_sphere(long object_index, wchar_t const *name, long node_index)
{
	long sphere_index = geometry->spheres.new_element_index();
	intermediate_sphere *sphere = geometry->spheres.get_element(sphere_index);
	intermediate_object_instance const *instance = scene->get_instance(object_index);
	intermediate_sphere_definition const *definition = scene->get_sphere_definition(scene->get_definition(instance->definition_index));
	bool report_unspecified_material_flag = true;

	csstrnzcpy(sphere->name, name, NUMBEROF(sphere->name));
	sphere->node_index = node_index;
	sphere->material_index = get_material_index(definition->material_index, name, &report_unspecified_material_flag);
	compute_node_relative_orientation(node_index, &instance->geometry_world_relative_orientation, &sphere->orientation);
	sphere->radius = definition->radius;

	return sphere_index;
}

long intermediate_scene_geometry_munger::add_box(long object_index, wchar_t const *name, long node_index)
{
	long box_index = geometry->boxes.new_element_index();
	intermediate_box *box = geometry->boxes.get_element(box_index);
	intermediate_object_instance const *instance = scene->get_instance(object_index);
	intermediate_box_definition const *definition = scene->get_box_definition(scene->get_definition(instance->definition_index));
	bool report_unspecified_material_flag = true;

	csstrnzcpy(box->name, name, NUMBEROF(box->name));
	box->node_index = node_index;
	box->material_index = get_material_index(definition->material_index, name, &report_unspecified_material_flag);
	compute_node_relative_orientation(node_index, &instance->geometry_world_relative_orientation, &box->orientation);
	box->width = definition->half_extents.i;
	box->length = definition->half_extents.j;
	box->height = definition->half_extents.k;

	return box_index;
}

/* The original leaves the height of the capsule as it is. */
long intermediate_scene_geometry_munger::add_capsule(long object_index, wchar_t const *name, long node_index)
{
	long capsule_index = geometry->capsules.new_element_index();
	intermediate_capsule *capsule = geometry->capsules.get_element(capsule_index);
	intermediate_object_instance const *instance = scene->get_instance(object_index);
	intermediate_pill_definition const *definition = scene->get_pill_definition(scene->get_definition(instance->definition_index));
	bool report_unspecified_material_flag = true;

	csstrnzcpy(capsule->name, name, sizeof(capsule->name));
	capsule->node_index = node_index;
	capsule->material_index = get_material_index(definition->material_index, name, &report_unspecified_material_flag);
	compute_node_relative_orientation(node_index, &instance->geometry_world_relative_orientation, &capsule->orientation);
	capsule->radius = definition->radius;

	return capsule_index;
}

long intermediate_scene_geometry_munger::add_convex_shape(long object_index, wchar_t const *name, long node_index)
{
	long convex_shape_index = NONE;
	intermediate_mesh_instance const *instance = scene->get_mesh_instance(scene->get_instance(object_index));
	intermediate_mesh_definition const *definition = scene->get_mesh_definition(scene->get_definition(instance->definition_index));

	if (definition->triangles.count > 0 && definition->vertices.count > 0)
	{
		intermediate_convex_shape *convex_shape;
		bool report_unspecified_material_flag = true;

		convex_shape_index = geometry->convex_shapes.new_element_index();
		convex_shape = geometry->convex_shapes.get_element(convex_shape_index);

		csstrnzcpy(convex_shape->name, name, sizeof(convex_shape->name));
		convex_shape->node_index = node_index;
		convex_shape->material_index = get_material_index(definition->triangles.element(0).material_index, name, &report_unspecified_material_flag);
		compute_node_relative_orientation(node_index, &instance->geometry_world_relative_orientation, &convex_shape->orientation);

		convex_shape->points.resize(definition->vertices.count);
		for (long point_index = 0; point_index < convex_shape->points.count; point_index++)
		{
			convex_shape->points.element(point_index) = definition->vertices.element(point_index).position;
		}
	}

	return convex_shape_index;
}

void intermediate_scene_geometry_munger::compute_node_relative_orientation(long node_index, real_orientation const *orientation, real_orientation *result) const
{
	if (node_index != NONE)
	{
		intermediate_node const *node = geometry->nodes.get_element(node_index);
		real_orientation world_node_relative_orientation;

		orientation_inverse(&node->orientation, &world_node_relative_orientation);
		orientations_multiply(&world_node_relative_orientation, orientation, result);
	}
	else
	{
		*result = *orientation;
	}
}

long intermediate_scene_geometry_munger::get_instance_path_index(long definition_index)
{
	long xref_path_index = get_known_instance_path_index(definition_index);

	if (xref_path_index == NONE && definition_index != NONE)
	{
		intermediate_object_definition const *definition = scene->get_definition(definition_index);

		for (long index = 0; index < geometry->instance_paths.count; index++)
		{
			intermediate_instance_path const *path = geometry->instance_paths.get_element(index);

			if (!wcscmp(path->path, definition->remote_reference_path) && !wcscmp(path->name, definition->remote_reference_name))
			{
				xref_path_index = index;
				break;
			}
		}

		if (xref_path_index == NONE)
		{
			intermediate_instance_path *path;

			xref_path_index = geometry->instance_paths.new_element_index();
			path = geometry->instance_paths.get_element(xref_path_index);
			csstrnzcpy(path->path, definition->remote_reference_path, NUMBEROF(path->path));
			csstrnzcpy(path->name, definition->remote_reference_name, NUMBEROF(path->name));
		}

		match_assert(THIS_FILE, 373, xref_path_index!=NONE);

		instance_path_indices.element(definition_index) = xref_path_index;
	}

	return xref_path_index;
}

/* NONE has no element: it stays NONE */
long intermediate_scene_geometry_munger::get_known_instance_path_index(long definition_index) const
{
	long xref_path_index = NONE;

	if (definition_index != NONE)
	{
		xref_path_index = instance_path_indices.element(definition_index);
	}

	return xref_path_index;
}

long intermediate_scene_geometry_munger::get_material_index(long material_index, wchar_t const *name, bool *warn_about_missing_material)
{
	long geometry_material_index = material_indices.element(material_index + 1);

	if (geometry_material_index == NONE)
	{
		intermediate_scene_material k_invalid_scene_material = { L"unspecified", L"unspecified" };
		intermediate_scene_material const *scene_material = material_index != NONE ? scene->materials.get_element(material_index) : &k_invalid_scene_material;

		for (long index = 0; index < geometry->materials.count; index++)
		{
			intermediate_material const *material = geometry->materials.get_element(index);

			if (!wcscmp(material->shader_name, scene_material->shader) && !wcscmp(material->name, scene_material->name))
			{
				geometry_material_index = index;
				break;
			}
		}

		if (geometry_material_index == NONE)
		{
			intermediate_material *material;

			geometry_material_index = geometry->materials.new_element_index();
			material = geometry->materials.get_element(geometry_material_index);
			csstrnzcpy(material->shader_name, scene_material->shader, NUMBEROF(material->shader_name));
			csstrnzcpy(material->name, scene_material->name, NUMBEROF(material->name));
		}

		match_assert(THIS_FILE, 431, geometry_material_index!=NONE);

		material_indices.element(material_index + 1) = geometry_material_index;
	}

	if (material_index == NONE && *warn_about_missing_material)
	{
		error(_error_silent, c_string_resource(3688).c_str(), c_string_converter(name).get_wide());
		*warn_about_missing_material = false;
	}

	return geometry_material_index;
}
