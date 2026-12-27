#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "math/real_math.h"
#include "models/model_definitions.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "physics/havok_shapes.h"
#include "physics/havok_utilities.h"
#include "physics/physics_model_definitions.h"
#include "physics/physics_models.h"
#include "render/render_debug.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

#include "physics_model_layout.h"
#include "havok_shape_layout.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\physics\\physics_models.cpp"

/* ---------- public code */

bool physics_model_instance_new(s_physics_model_instance *instance, long object_index)
{
	bool success = false;
	object_datum *object = object_get(object_index);
	match_assert(THIS_FILE, 38, object);
	object_definition *object_definition = object_definition_get(object->definition_index);
	match_assert(THIS_FILE, 40, object_definition);
	if (object_definition->object.model.index != NONE)
	{
		s_model_definition *model = model_definition_get(object_definition->object.model.index);
		if (model->physics_model.index != NONE)
		{
			s_physics_model_definition *physics_model = physics_model_definition_get(model->physics_model.index);
			long region_count;
			char *region_permutation_indices;
			long node_matrices_count;
			real_matrix4x3 const *node_matrices;

			object_get_region_information(object_index, &region_count, &region_permutation_indices, NULL, NULL);
			node_matrices = object_get_node_matrices(object_index, &node_matrices_count);

			match_assert(THIS_FILE, 56, region_count==model->runtime_regions.count);
			match_assert(THIS_FILE, 57, node_matrices_count==model->runtime_nodes.count);

			instance->object_index = object_index;
			instance->havok_component_index = object->object.havok_component_index;
			object_get_world_matrix(object_index, &instance->object_matrix);
			instance->model_definition_index = object_definition->object.model.index;
			instance->physics_model_definition_index = model->physics_model.index;
			instance->model = model;
			instance->physics_model = physics_model;
			instance->region_permutation_indices = region_permutation_indices;
			instance->matrices = node_matrices;
			success = true;
		}
	}
	return success;
}

char s_physics_model_instance::get_region_permutation_index(long region_index) const
{
	match_assert(THIS_FILE, 82, region_index>=0 && region_index<model->runtime_regions.count);
	return region_permutation_indices[region_index];
}

real_matrix4x3 const *s_physics_model_instance::get_node_matrix(long node_index) const
{
	if (node_index == NONE)
	{
		return &object_matrix;
	}
	else
	{
		match_assert(THIS_FILE, 95, node_index>=0 && node_index<physics_model->nodes.count);
		return &matrices[node_index];
	}
}

void render_debug_physics_model(s_physics_model_instance const *instance, real_argb_color const *color)
{
	object_datum *object = object_get(instance->object_index);
	object_definition *object_definition = object_definition_get(object->definition_index);
	for (long region_index = 0; region_index < instance->model->runtime_regions.count; region_index++)
	{
		s_model_region *region = TAG_BLOCK_GET_ELEMENT(&instance->model->runtime_regions, region_index, s_model_region);
		long permutation_index = instance->get_region_permutation_index(region_index);
		if (region->physics_region_index != NONE && permutation_index != NONE)
		{
			s_model_permutation *permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, permutation_index, s_model_permutation);
			match_assert(THIS_FILE, 118, permutation);
			if (permutation->physics_permutation_index != NONE)
			{
				s_physics_model_region *physics_region = TAG_BLOCK_GET_ELEMENT(&instance->physics_model->regions, region->physics_region_index, s_physics_model_region);
				s_physics_model_permutation *physics_permutation = TAG_BLOCK_GET_ELEMENT(&physics_region->permutations, permutation->physics_permutation_index, s_physics_model_permutation);
				match_assert(THIS_FILE, 124, physics_permutation);
				for (long rigid_body_index_index = 0; rigid_body_index_index < physics_permutation->rigid_body_indices.count; rigid_body_index_index++)
				{
					s_physics_model_rigid_body *rigid_body = TAG_BLOCK_GET_ELEMENT(&instance->physics_model->rigid_bodies, *TAG_BLOCK_GET_ELEMENT(&physics_permutation->rigid_body_indices, rigid_body_index_index, short), s_physics_model_rigid_body);
					real_matrix4x3 const *matrix = instance->get_node_matrix(rigid_body->node_index);
					real_point3d center_of_mass;
					real_point3d_from_hkVector4(&center_of_mass, reinterpret_cast<hkVector4 const *>(rigid_body->center_of_mass));
					matrix4x3_transform_point(matrix, &center_of_mass, &center_of_mass);
					render_debug_vectors(true, &center_of_mass, &matrix->forward, &matrix->up, object_definition->object.bounding_radius);
					render_debug_physics_shape(rigid_body->shape, matrix, color);
				}
			}
		}
	}
}

// Partial views of the shape fields used by the debug renderer.
struct s_primitive_shape_layout : hkShape
{
	byte unknown08[0x10];
	real radius;
	byte unknown1C[4];
	real vertices[3][4];
};

struct s_multi_sphere_shape_layout : hkShape
{
	byte unknown08[0x10];
	long m_numSpheres;
	byte unknown1C[4];
	real spheres[8][4];
};

struct s_polyhedron_shape_layout : hkShape
{
	struct s_four_vectors
	{
		real x[4], y[4], z[4];
	};

	byte unknown08[0x38];
	s_four_vectors const *rotated_vertices;
	long rotated_vertex_count;
};

struct s_list_shape_layout : hkShapeCollection
{
	byte unknown08[0x10];
	// Each list entry spans two pointer-sized slots. Only the first is read.
	hkShape const *const *child_slots;
};

struct s_transform_shape_layout : s_havok_child_shape_layout
{
	byte transform[0x40];
};

struct s_sweep_shape_layout : hkShape
{
	byte unknown08[0x38];
	hkShape const *child;
};

void render_debug_physics_shape(hkShape const *shape, real_matrix4x3 const *matrix, real_argb_color const *color)
{
	switch (shape->getType())
	{
	case HK_SHAPE_SPHERE:
	{
		s_primitive_shape_layout const *sphere_shape = static_cast<s_primitive_shape_layout const *>(shape);
		render_debug_sphere(true, &matrix->position, sphere_shape->radius, color);
	}
	break;
	case HK_SHAPE_MULTI_SPHERE:
	{
		s_multi_sphere_shape_layout const *multi_sphere_shape = static_cast<s_multi_sphere_shape_layout const *>(shape);
		match_vassert(THIS_FILE, 167, IN_RANGE(multi_sphere_shape->m_numSpheres, 0, 8), "IN_RANGE(multi_sphere_shape->m_numSpheres, 0, hkMultiSphereShape::MAX_SPHERES)");
		for (long multi_sphere_index = 0; multi_sphere_index < multi_sphere_shape->m_numSpheres; multi_sphere_index++)
		{
			real const *sphere = multi_sphere_shape->spheres[multi_sphere_index];
			real_point3d sphere_position;
			real_point3d_from_hkVector4(&sphere_position, reinterpret_cast<hkVector4 const *>(sphere));
			matrix4x3_transform_point(matrix, &sphere_position, &sphere_position);
			render_debug_sphere(true, &sphere_position, sphere[3], color);
		}
	}
	break;
	case HK_SHAPE_CAPSULE:
	{
		s_primitive_shape_layout const *pill_shape = static_cast<s_primitive_shape_layout const *>(shape);
		real_point3d base;
		real_point3d top;
		real_vector3d height;
		real_point3d_from_hkVector4(&base, reinterpret_cast<hkVector4 const *>(pill_shape->vertices[0]));
		real_point3d_from_hkVector4(&top, reinterpret_cast<hkVector4 const *>(pill_shape->vertices[1]));
		matrix4x3_transform_point(matrix, &base, &base);
		matrix4x3_transform_point(matrix, &top, &top);
		vector_from_points3d(&base, &top, &height);
		if (magnitude_squared3d(&height) < 0.001f * 0.001f)
		{
			render_debug_sphere(true, &base, pill_shape->radius, color);
		}
		else
		{
			render_debug_pill(true, &base, &height, pill_shape->radius, color);
		}
	}
	break;
	case HK_SHAPE_TRIANGLE:
	{
		s_primitive_shape_layout const *triangle_shape = static_cast<s_primitive_shape_layout const *>(shape);
		real_point3d p0;
		real_point3d p1;
		real_point3d p2;
		real_point3d_from_hkVector4(&p0, reinterpret_cast<hkVector4 const *>(triangle_shape->vertices[0]));
		real_point3d_from_hkVector4(&p1, reinterpret_cast<hkVector4 const *>(triangle_shape->vertices[1]));
		real_point3d_from_hkVector4(&p2, reinterpret_cast<hkVector4 const *>(triangle_shape->vertices[2]));
		matrix4x3_transform_point(matrix, &p0, &p0);
		matrix4x3_transform_point(matrix, &p1, &p1);
		matrix4x3_transform_point(matrix, &p2, &p2);
		render_debug_triangle(true, &p0, &p1, &p2, color);
	}
	break;
	case HK_SHAPE_BOX:
	{
		s_primitive_shape_layout const *box_shape = static_cast<s_primitive_shape_layout const *>(shape);
		real_rectangle3d bounds;
		real_rectangle3d_from_hkVector4_half_extents(&bounds, reinterpret_cast<hkVector4 const *>(box_shape->vertices[0]));
		render_debug_box_outline_oriented(true, &bounds, matrix, color);
	}
	break;
	case HK_SHAPE_CONVEX_VERTICES:
	{
		s_polyhedron_shape_layout const *polyhedron_shape = static_cast<s_polyhedron_shape_layout const *>(shape);
		for (long four_vectors_index = 0; four_vectors_index < polyhedron_shape->rotated_vertex_count; four_vectors_index++)
		{
			s_polyhedron_shape_layout::s_four_vectors const *four_vectors = &polyhedron_shape->rotated_vertices[four_vectors_index];
			for (long point_index = 0; point_index < 4; point_index++)
			{
				real_point3d point;
				set_real_point3d(&point, four_vectors->x[point_index], four_vectors->y[point_index], four_vectors->z[point_index]);
				matrix4x3_transform_point(matrix, &point, &point);
				render_debug_point(true, &point, 0.125f, color);
			}
		}
	}
	break;
	case HK_SHAPE_TRANSFORM:
	{
		s_transform_shape_layout const *transform_shape = static_cast<s_transform_shape_layout const *>(shape);
		real_matrix4x3 transform_matrix;
		matrix4x3_from_hkTransform(&transform_matrix, reinterpret_cast<hkTransform const *>(transform_shape->transform));
		matrix4x3_multiply(matrix, &transform_matrix, &transform_matrix);
		render_debug_physics_shape(transform_shape->child, &transform_matrix, color);
	}
	break;
	case HK_SHAPE_LIST:
	{
		s_list_shape_layout const *list_shape = static_cast<s_list_shape_layout const *>(shape);
		long child_index;
		for (child_index = 0; child_index < list_shape->getNumChildShapes(); child_index++)
		{
			render_debug_physics_shape(list_shape->child_slots[child_index * 2], matrix, color);
		}
	}
	break;
	case HK_SHAPE_MOPP:
	{
		s_havok_child_shape_layout const *mopp_shape = static_cast<s_havok_child_shape_layout const *>(shape);
		render_debug_physics_shape(mopp_shape->child, matrix, color);
	}
	break;
	case HK_SHAPE_BV:
	{
		s_havok_child_shape_layout const *bv_shape = static_cast<s_havok_child_shape_layout const *>(shape);
		render_debug_physics_shape(bv_shape->child, matrix, color);
	}
	break;
	case HK_SHAPE_BV_TREE:
	{
		s_havok_child_shape_layout const *bv_tree_shape = static_cast<s_havok_child_shape_layout const *>(shape);
		render_debug_physics_shape(bv_tree_shape->child, matrix, color);
	}
	break;
	case HK_SHAPE_UTILITY_CONVEX_SWEEP:
	{
		s_sweep_shape_layout const *convex_sweep_shape = static_cast<s_sweep_shape_layout const *>(shape);
		render_debug_physics_shape(convex_sweep_shape->child, matrix, color);
	}
	break;
	case HK_SHAPE_COLLISION_SURFACE:
	{
		c_collision_surface_shape const *collision_surface_shape = reinterpret_cast<c_collision_surface_shape const *>(shape);
		for (long vertex_index0 = 0; vertex_index0 < collision_surface_shape->get_vertex_count(); vertex_index0++)
		{
			real_point3d transformed_position0;
			real_point3d transformed_position1;
			long vertex_index1 = (vertex_index0 + 1) % collision_surface_shape->get_vertex_count();
			real_point3d_from_hkVector4(&transformed_position0, collision_surface_shape->get_vertex(vertex_index0));
			matrix4x3_transform_point(matrix, &transformed_position0, &transformed_position0);
			real_point3d_from_hkVector4(&transformed_position1, collision_surface_shape->get_vertex(vertex_index1));
			matrix4x3_transform_point(matrix, &transformed_position1, &transformed_position1);
			render_debug_line(true, &transformed_position0, &transformed_position1, color);
		}
	}
	break;
	}
}
