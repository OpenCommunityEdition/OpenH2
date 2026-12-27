/* ---------- headers */

#include "cseries/cseries.h"
#include "physics/havok_math.h"
#include "physics/havok_sdk_shapes.h"
#include "cache/cache_files.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "models/model_definitions.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "physics/havok_utilities.h"
#include "physics/physics_model_definitions.h"
#include "physics/physics_models.h"
#include "render/old_render_debug.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\physics\\physics_models.cpp"

/* ---------- code */

bool physics_model_instance_new(s_physics_model_instance *instance, long object_index)
{
	bool success = false;
	object_datum *object = object_get(object_index);
	object_definition *definition = object_definition_get(object->definition_index);

	if (definition->object.model.index != NONE)
	{
		s_model_definition *model = model_definition_get(definition->object.model.index);

		if (model->physics_model.index != NONE)
		{
			s_physics_model_definition *physics_model = physics_model_definition_get(model->physics_model.index);

			instance->object_index = object_index;
			object_get_world_matrix(object_index, &instance->object_matrix);
			instance->model = model;
			instance->physics_model = physics_model;
			instance->region_permutation_indices = object->object.region_states;
			instance->matrices = object_get_node_matrices(object_index);
			success = true;
		}
	}

	return success;
}

char s_physics_model_instance::get_region_permutation_index(long region_index) const
{
	match_assert(THIS_FILE, 59, region_index>=0 && region_index<model->runtime_regions.count);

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
		match_assert(THIS_FILE, 72, node_index>=0 && node_index<physics_model->nodes.count);

		return &matrices[node_index];
	}
}

void render_debug_physics_model(s_physics_model_instance const *instance)
{
	object_datum *object = object_get(instance->object_index);
	object_definition *definition = object_definition_get(object->definition_index);
	long region_index;

	for (region_index = 0; region_index < instance->model->runtime_regions.count; region_index++)
	{
		s_model_region *region = TAG_BLOCK_GET_ELEMENT(&instance->model->runtime_regions, region_index, s_model_region);

		if (region->physics_region_index != NONE)
		{
			s_model_permutation *permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, instance->get_region_permutation_index(region_index), s_model_permutation);

			if (permutation->physics_permutation_index != NONE)
			{
				s_physics_model_region *physics_region = TAG_BLOCK_GET_ELEMENT(&instance->physics_model->regions, region->physics_region_index, s_physics_model_region);
				s_physics_model_permutation *physics_permutation = TAG_BLOCK_GET_ELEMENT(&physics_region->permutations, permutation->physics_permutation_index, s_physics_model_permutation);
				long index;

				for (index = 0; index < physics_permutation->rigid_body_indices.count; index++)
				{
					s_physics_model_rigid_body *rigid_body = TAG_BLOCK_GET_ELEMENT(&instance->physics_model->rigid_bodies, *TAG_BLOCK_GET_ELEMENT(&physics_permutation->rigid_body_indices, index, short), s_physics_model_rigid_body);
					real_matrix4x3 const *matrix = instance->get_node_matrix(rigid_body->node_index);
					real_point3d center_of_mass;

					real_point3d_from_hkVector4(&center_of_mass, &rigid_body->center_of_mass);
					matrix4x3_transform_point(matrix, &center_of_mass, &center_of_mass);
					OLD_render_debug_vectors(true, &center_of_mass, &matrix->forward, &matrix->up, definition->object.bounding_radius);
					render_debug_physics_shape(rigid_body->shape, matrix);
				}
			}
		}
	}
}

void render_debug_physics_shape(hkShape const *shape, real_matrix4x3 const *matrix)
{
	switch (shape->getPrimaryType())
	{
	case HK_SHAPE_SPHERE:
		{
			hkSphereShape const *sphere_shape = static_cast<hkSphereShape const *>(shape);

			OLD_render_debug_sphere(true, &matrix->position, sphere_shape->getRadius(), global_real_argb_white);
		}
		break;
	case HK_SHAPE_LINE_SEGMENT:
		{
			hkLineSegmentShape const *pill_shape = static_cast<hkLineSegmentShape const *>(shape);
			real_point3d bottom;
			real_point3d top;
			real_vector3d height;

			real_point3d_from_hkVector4(&bottom, &pill_shape->getBottom());
			real_point3d_from_hkVector4(&top, &pill_shape->getTop());
			matrix4x3_transform_point(matrix, &bottom, &bottom);
			matrix4x3_transform_point(matrix, &top, &top);
			vector_from_points3d(&bottom, &top, &height);
			OLD_render_debug_pill(true, &bottom, &height, pill_shape->getRadius(), global_real_argb_white);
		}
		break;
	case HK_SHAPE_TRIANGLE:
		{
			hkTriangleShape const *triangle = static_cast<hkTriangleShape const *>(shape);
			real_point3d point0;
			real_point3d point1;
			real_point3d point2;

			real_point3d_from_hkVector4(&point0, &triangle->getVertex(0));
			real_point3d_from_hkVector4(&point1, &triangle->getVertex(1));
			real_point3d_from_hkVector4(&point2, &triangle->getVertex(2));
			matrix4x3_transform_point(matrix, &point0, &point0);
			matrix4x3_transform_point(matrix, &point1, &point1);
			matrix4x3_transform_point(matrix, &point2, &point2);
			OLD_render_debug_triangle(true, &point0, &point1, &point2, global_real_argb_white);
		}
		break;
	case HK_SHAPE_BOX:
		{
			hkBoxShape const *box_shape = static_cast<hkBoxShape const *>(shape);
			real_rectangle3d bounds;

			real_rectangle3d_from_hkVector4_half_extents(&bounds, &box_shape->getHalfExtent());
			OLD_render_debug_box_outline_oriented(true, &bounds, matrix, global_real_argb_white);
		}
		break;
	case HK_SHAPE_CONVEX_VERTICES:
		{
			hkConvexVerticesShape const *polyhedron_shape = static_cast<hkConvexVerticesShape const *>(shape);
			long vertices_index;

			for (vertices_index = 0; vertices_index < polyhedron_shape->m_rotatedVertices.getSize(); vertices_index++)
			{
				hkConvexVerticesShape::FourVectors const &vertices = polyhedron_shape->m_rotatedVertices[vertices_index];
				long component_index;

				for (component_index = 0; component_index < 4; component_index++)
				{
					real_point3d point;

					set_real_point3d(&point, vertices.x(component_index), vertices.y(component_index), vertices.z(component_index));
					matrix4x3_transform_point(matrix, &point, &point);
					OLD_render_debug_point(true, &point, 0.125f, global_real_argb_white);
				}
			}
		}
		break;
	case HK_SHAPE_TRANSFORM:
		{
			hkTransformShape const *transform_shape = static_cast<hkTransformShape const *>(shape);
			real_matrix4x3 shape_matrix;

			matrix4x3_from_hkTransform(&shape_matrix, &transform_shape->getTransform());
			matrix4x3_multiply(matrix, &shape_matrix, &shape_matrix);
			render_debug_physics_shape(transform_shape->getChildShape(), &shape_matrix);
		}
		break;
	case HK_SHAPE_LIST:
		{
			hkListShape const *list_shape = static_cast<hkListShape const *>(shape);
			long child_shape_index;

			for (child_shape_index = 0; child_shape_index < list_shape->getNumChildShapes(); child_shape_index++)
			{
				render_debug_physics_shape(list_shape->getChildShape(child_shape_index), matrix);
			}
		}
		break;
	case HK_SHAPE_BV_TREE:
		{
			hkBvTreeShape const *mopp_shape = static_cast<hkBvTreeShape const *>(shape);

			render_debug_physics_shape(mopp_shape->getShapeCollection(), matrix);
		}
		break;
	}
}
