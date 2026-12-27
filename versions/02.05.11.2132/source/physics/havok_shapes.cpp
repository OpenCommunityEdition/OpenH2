/* ---------- headers */

#include "cseries/cseries.h"
#include "animations/animation_navigator.h"
#include "cache/cache_files.h"
#include "math/real_math.h"
#include "objects/objects.h"
#include "objects/scenery.h"
#include "objects/scenery_definitions.h"
#include "physics/breakable_surfaces.h"
#include "physics/collision_bsp.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/havok_sdk_shapes.h"
#include "physics/havok_shapes.h"
#include "physics/havok_utilities.h"
#include "physics/physics_model_definitions.h"
#include "physics/physics_models.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\physics\\havok_shapes.cpp"

/* ---------- code */

c_collision_surface_shape::c_collision_surface_shape(collision_bsp const *bsp, long surface_index, real_matrix4x3 const *matrix) :
	hkConvexShape(g_havok_shape_radius),
	m_point_count(0)
{
	long first_edge_index = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, surface_index, small_collision_surface)->first_edge_index;
	long edge_index = first_edge_index;

	do
	{
		small_collision_edge const *edge = TAG_BLOCK_GET_ELEMENT(&bsp->edges, edge_index, small_collision_edge);
		bool edge_is_reversed = edge->surface_indices[1] == surface_index;
		real_point3d const *p = &TAG_BLOCK_GET_ELEMENT(&bsp->vertices, edge->vertex_indices[edge_is_reversed], small_collision_vertex)->point;
		real_point3d q;

		if (matrix)
		{
			p = matrix4x3_transform_point(matrix, p, &q);
		}

		match_assert(THIS_FILE, 51, m_point_count<MAXIMUM_VERTICES_PER_COLLISION_SURFACE);
		m_points[m_point_count++].set(p->x, p->y, p->z);

		edge_index = edge->edge_indices[edge_is_reversed];
	}
	while (edge_index != first_edge_index);
}

hkShapeType c_collision_surface_shape::getPrimaryType() const
{
	return HK_SHAPE_COLLISION_SURFACE;
}

void c_collision_surface_shape::getAabb(hkTransform const &local_to_world, hkReal tolerance, hkAabb &out) const
{
	hkAabbUtil::calcAabb(local_to_world, &m_points[0](0), m_point_count, sizeof(hkVector4), out);
}

void c_collision_surface_shape::getCollisionSpheres(hkArray<hkSphere> &spheres) const
{
	spheres.setSize(m_point_count);

	for (long point_index = 0; point_index < m_point_count; point_index++)
	{
		spheres[point_index].setPosition(m_points[point_index]);
		spheres[point_index].setRadius(m_radius);
	}
}

void c_collision_surface_shape::getFirstVertex(hkVector4 &vertex) const
{
	vertex = m_points[0];
}

void c_collision_surface_shape::getSupportingVertex(hkVector4 const &direction, hkVector4 &vertex, int &vertex_index) const
{
	real best_projection = -hkMath::HK_REAL_MAX;
	long best_point_index = 0;

	for (long point_index = 0; point_index < m_point_count; point_index++)
	{
		real projection = m_points[point_index].dot3(direction);

		if (best_projection < projection)
		{
			best_projection = projection;
			best_point_index = point_index;
		}
	}

	vertex = m_points[best_point_index];
}

c_collision_geometry_shape::c_collision_geometry_shape(collision_bsp const *bsp) :
	m_bsp(bsp)
{
	real_rectangle3d b = *global_null_rectangle3d;

	for (long vertex_index = 0; vertex_index < m_bsp->vertices.count; vertex_index++)
	{
		real_rectangle3d_enclose_point(&b, &TAG_BLOCK_GET_ELEMENT(&m_bsp->vertices, vertex_index, small_collision_vertex)->point);
	}

	m_center.set((b.x0 + b.x1) * 0.5f, (b.y0 + b.y1) * 0.5f, (b.z0 + b.z1) * 0.5f);
	m_half_extent.set((b.x1 - b.x0) * 0.5f, (b.y1 - b.y0) * 0.5f, (b.z1 - b.z0) * 0.5f);
}

void c_collision_geometry_shape::getAabb(hkTransform const &local_to_world, hkReal tolerance, hkAabb &out) const
{
	hkAabbUtil::calcAabb(local_to_world, m_half_extent, m_center, tolerance, out);
}

int c_collision_geometry_shape::getNumChildShapes() const
{
	return m_bsp->surfaces.count;
}

hkShapeCollection::hkShapeKey c_collision_geometry_shape::getKeyAt(int i) const
{
	hkShapeKey key;

	key.index = i;
	key.type = 0;

	return key;
}

hkShape const *c_collision_geometry_shape::getChildShape(hkShapeKey const &key, AllocBuffer &buffer) const
{
	match_assert(THIS_FILE, 176, sizeof(c_collision_surface_shape)<=HK_GET_SHAPE_BUFFER_SIZE);

	return new (buffer) c_collision_surface_shape(m_bsp, key.index, NULL);
}

c_collision_bsp_shape::c_collision_bsp_shape(c_collision_geometry_shape const *collision_geometry_shape) :
	hkBvTreeShape(collision_geometry_shape)
{
}

void c_collision_bsp_shape::getAabb(hkTransform const &local_to_world, hkReal tolerance, hkAabb &out) const
{
	m_shapeCollection->getAabb(local_to_world, tolerance, out);
}

void c_collision_bsp_shape::querySphere(hkSphere const &sphere, hkArray<hkShapeCollection::hkShapeKey> &hits) const
{
	collision_bsp const *bsp = static_cast<c_collision_geometry_shape const *>(m_shapeCollection)->m_bsp;
	real_point3d center;
	real radius;
	collision_bsp_test_sphere_result result;

	real_point3d_from_hkVector4(&center, &sphere.getPosition());
	radius = sphere.getRadius() + 0.00048828125f;

	if (collision_bsp_test_sphere(bsp, MAXIMUM_BREAKABLE_SURFACES_PER_MAP, breakable_surface_flags_get(), &center, radius, &result))
	{
		hits.setSize(result.surface_count);

		for (long surface_index = 0; surface_index < result.surface_count; surface_index++)
		{
			hits[surface_index].index = result.surface_indices[surface_index];
			hits[surface_index].type = 0;
		}
	}
}

void c_collision_bsp_shape::queryObb(hkTransform const &obb_to_world, hkVector4 const &extent, hkReal tolerance, hkArray<hkShapeCollection::hkShapeKey> &hits) const
{
	hkVector4 half_extent;

	half_extent.setAll(tolerance);
	half_extent.add4(extent);

	querySphere(hkSphere(obb_to_world.getTranslation(), half_extent.length3()), hits);
}

void c_collision_bsp_shape::queryAabb(hkAabb const &aabb, hkReal tolerance, hkArray<hkShapeCollection::hkShapeKey> &hits) const
{
	hkVector4 center;
	hkVector4 half_extent;

	center.setAdd4(aabb.m_min, aabb.m_max);
	center.mul4(0.5f);
	half_extent.setAll(tolerance);
	half_extent.add4(aabb.m_max);
	half_extent.sub4(aabb.m_min);

	querySphere(hkSphere(center, half_extent.length3()), hits);
}

c_environment_shape::c_environment_shape()
{
	collision_bsp *bsp = global_collision_bsp_get();
	real_rectangle3d bounds = *global_null_rectangle3d;

	for (long vertex_index = 0; vertex_index < bsp->vertices.count; vertex_index++)
	{
		real_rectangle3d_enclose_point(&bounds, &TAG_BLOCK_GET_ELEMENT(&bsp->vertices, vertex_index, small_collision_vertex)->point);
	}

	m_center.set((bounds.x0 + bounds.x1) * 0.5f, (bounds.y0 + bounds.y1) * 0.5f, (bounds.z0 + bounds.z1) * 0.5f);
	m_half_extent.set((bounds.x1 - bounds.x0) * 0.5f, (bounds.y1 - bounds.y0) * 0.5f, (bounds.z1 - bounds.z0) * 0.5f);

	{
		c_object_iterator<scenery_datum> iterator;

		iterator.begin(_object_mask_scenery, 0);
		while (iterator.next())
		{
			scenery_datum *scenery = iterator.get_datum();

			if (scenery->object.animation.valid_graph())
			{
				scenery_definition *definition = scenery_definition_get(scenery->definition_index);

				if (!TEST_FLAG(definition->scenery.flags, _scenery_physically_simulated_bit))
				{
					s_physics_model_instance instance;

					if (physics_model_instance_new(&instance, iterator.get_index()) &&
						instance.physics_model->rigid_bodies.count > 0 &&
						TAG_BLOCK_GET_ELEMENT(&instance.physics_model->rigid_bodies, 0, s_physics_model_rigid_body)->node_index == NONE)
					{
						m_scenery_indices.pushBack(iterator.get_index());
					}
				}
			}
		}
	}
}

void c_environment_shape::getAabb(hkTransform const &local_to_world, hkReal tolerance, hkAabb &out) const
{
	hkAabbUtil::calcAabb(local_to_world, m_half_extent, m_center, tolerance, out);
}

int c_environment_shape::getNumChildShapes() const
{
	return global_collision_bsp_get()->surfaces.count + m_scenery_indices.getSize();
}

hkShapeCollection::hkShapeKey c_environment_shape::getKeyAt(int i) const
{
	hkShapeKey key;

	if (i < global_collision_bsp_get()->surfaces.count)
	{
		key.index = i;
		key.type = _environment_shape_key_surface;
	}
	else
	{
		key.index = i - global_collision_bsp_get()->surfaces.count;
		key.type = _environment_shape_key_scenery;
	}

	return key;
}

hkShape const *c_environment_shape::getChildShape(hkShapeKey const &key, AllocBuffer &buffer) const
{
	hkShape const *shape = NULL;

	if (key.type == _environment_shape_key_surface)
	{
		match_assert(THIS_FILE, 366, sizeof(c_collision_surface_shape)<=HK_GET_SHAPE_BUFFER_SIZE);

		shape = new (buffer) c_collision_surface_shape(global_collision_bsp_get(), key.index, NULL);
	}
	else
	{
		s_physics_model_instance instance;

		if (physics_model_instance_new(&instance, m_scenery_indices[key.index]))
		{
			s_physics_model_rigid_body *rigid_body = TAG_BLOCK_GET_ELEMENT(&instance.physics_model->rigid_bodies, 0, s_physics_model_rigid_body);
			hkTransformShape *transform_shape = new (buffer) hkTransformShape(rigid_body->shape);
			hkTransform transform;

			hkTransform_from_matrix4x3(&transform, instance.get_node_matrix(NONE));
			transform_shape->setTransform(transform);
			shape = transform_shape;
		}
	}

	return shape;
}
