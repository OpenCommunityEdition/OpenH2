#ifndef __HAVOK_SHAPES_H__
#define __HAVOK_SHAPES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/havok_sdk_shapes.h"

/* ---------- constants */

/* The type of c_collision_surface_shape. */
#define HK_SHAPE_COLLISION_SURFACE HK_SHAPE_USER0

/* The type of a key of c_environment_shape. */
enum
{
	_environment_shape_key_surface = 0,
	_environment_shape_key_scenery
};

/* ---------- classes */

/* One surface of a collision bsp. */
class c_collision_surface_shape :
	public hkConvexShape
{
public:
	c_collision_surface_shape(collision_bsp const *bsp, long surface_index, real_matrix4x3 const *matrix);

	virtual hkShapeType getPrimaryType() const;
	virtual void getAabb(hkTransform const &local_to_world, hkReal tolerance, hkAabb &out) const;
	virtual void getCollisionSpheres(hkArray<hkSphere> &spheres) const;
	virtual void getSupportingVertex(hkVector4 const &direction, hkVector4 &vertex, int &vertex_index) const;
	virtual void getFirstVertex(hkVector4 &vertex) const;

private:
	long m_point_count;
	hkVector4 m_points[MAXIMUM_VERTICES_PER_COLLISION_SURFACE];
};

/* All surfaces of a collision bsp. */
class c_collision_geometry_shape :
	public hkShapeCollection
{
public:
	c_collision_geometry_shape(collision_bsp const *bsp);

	virtual void getAabb(hkTransform const &local_to_world, hkReal tolerance, hkAabb &out) const;
	virtual int getNumChildShapes() const;
	virtual hkShapeKey getKeyAt(int i) const;
	virtual hkShape const *getChildShape(hkShapeKey const &key, AllocBuffer &buffer) const;

	collision_bsp const *m_bsp;
	hkVector4 m_center;
	hkVector4 m_half_extent;
};

/* Finds the surfaces of a c_collision_geometry_shape with its collision bsp. */
class c_collision_bsp_shape :
	public hkBvTreeShape
{
public:
	c_collision_bsp_shape(c_collision_geometry_shape const *collision_geometry_shape);

	virtual void getAabb(hkTransform const &local_to_world, hkReal tolerance, hkAabb &out) const;
	virtual void querySphere(hkSphere const &sphere, hkArray<hkShapeCollection::hkShapeKey> &hits) const;
	virtual void queryObb(hkTransform const &obb_to_world, hkVector4 const &extent, hkReal tolerance, hkArray<hkShapeCollection::hkShapeKey> &hits) const;
	virtual void queryAabb(hkAabb const &aabb, hkReal tolerance, hkArray<hkShapeCollection::hkShapeKey> &hits) const;
};

/* The structure bsp and the scenery that never moves. */
class c_environment_shape :
	public hkShapeCollection
{
public:
	c_environment_shape();

	virtual void getAabb(hkTransform const &local_to_world, hkReal tolerance, hkAabb &out) const;
	virtual int getNumChildShapes() const;
	virtual hkShapeKey getKeyAt(int i) const;
	virtual hkShape const *getChildShape(hkShapeKey const &key, AllocBuffer &buffer) const;

private:
	hkVector4 m_center;
	hkVector4 m_half_extent;
	hkArray<long> m_scenery_indices;
};

/* ---------- globals */

extern real g_havok_shape_radius;

#endif // __HAVOK_SHAPES_H__
