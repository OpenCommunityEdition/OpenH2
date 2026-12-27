#ifndef __HAVOK_SDK_SHAPES_H__
#define __HAVOK_SDK_SHAPES_H__
#pragma once

/* The shapes of Havok as they were in the version that the game was linked with. Bungie gave them constructors for objects
   that were loaded with a tag: they set the virtual table, and with a second argument the pointers, and leave everything
   else alone. */

/* ---------- headers */

#include "physics/havok_base.h"
#include "physics/havok_math.h"

/* ---------- constants */

#define HK_TRANSFORM_SHAPE_H HK_INCLUDE_PATH "hkcollide2\\shape\\hkTransformShape.h"

enum hkShapeType
{
	HK_SHAPE_CONVEX = 1,
	HK_SHAPE_BV_TREE = 2,
	HK_SHAPE_SPHERE = 5,
	HK_SHAPE_TRIANGLE = 7,
	HK_SHAPE_BOX = 8,
	HK_SHAPE_LINE_SEGMENT = 10,
	HK_SHAPE_CONVEX_VERTICES = 11,
	HK_SHAPE_LIST = 16,
	HK_SHAPE_COLLECTION = 17,
	HK_SHAPE_USER0 = 18,
	HK_SHAPE_USER1,
	HK_SHAPE_USER2,
	HK_SHAPE_USER3,
	HK_SHAPE_USER4,
	HK_SHAPE_USER5,
	HK_SHAPE_USER6,
	HK_SHAPE_USER7,
	HK_SHAPE_TRANSFORM
};

enum
{
	HK_GET_SHAPE_BUFFER_SIZE = 256
};

/* ---------- classes */

/* The code follows the header. */
class hkMoppCode
{
public:
	void addReference() const;
	void removeReference();

	int getSize() const
	{
		return m_size;
	}

private:
	hkVector4 m_offset;
	int m_size;
	int m_pad[3];
};

class hkShape :
	public hkReferencedObject
{
public:
	struct hkRayResults;

	HK_DECLARE_CLASS_ALLOCATOR(HK_MEMORY_CLASS_CDINFO);

	virtual hkShapeType getPrimaryType() const = 0;
	virtual hkShapeType getSecondaryType() const = 0;
	virtual void getAabb(hkTransform const &localToWorld, hkReal tolerance, hkAabb &out) const = 0;
	virtual void getBoundingSphere(hkSphere &sphere) const;
	virtual void getBoundingSupport(hkVector4 const &direction, hkVector4 &support, hkReal &distance) const;

	virtual int castRay(hkVector4 const &from, hkVector4 const &to, hkRayResults &results) const
	{
		return 0;
	}

	virtual int castAabb(hkVector4 const &from, hkVector4 const &to, hkRotation const &rotation, hkVector4 const &halfExtents, hkRayResults &results) const;

	void *getUserData()
	{
		return m_userData;
	}

	void const *getUserData() const
	{
		return const_cast<hkShape *>(this)->getUserData();
	}

protected:
	HK_FORCE_INLINE hkShape()
	{
	}

	HK_FORCE_INLINE hkShape(bool finish, void *user_data)
	{
		m_userData = user_data;
	}

	void *m_userData;
};

class hkCollisionSpheresShape :
	public hkShape
{
public:
	virtual void getCollisionSpheres(hkArray<hkSphere> &spheres) const = 0;

protected:
	HK_FORCE_INLINE hkCollisionSpheresShape()
	{
	}

	HK_FORCE_INLINE hkCollisionSpheresShape(bool finish)
	{
	}

	HK_FORCE_INLINE hkCollisionSpheresShape(bool finish, void *user_data) :
		hkShape(finish, user_data)
	{
	}
};

class hkConvexShape :
	public hkCollisionSpheresShape
{
public:
	virtual hkShapeType getSecondaryType() const
	{
		return HK_SHAPE_CONVEX;
	}

	virtual void getBoundingSupport(hkVector4 const &direction, hkVector4 &support, hkReal &distance) const;
	virtual void getSupportingVertex(hkVector4 const &direction, hkVector4 &vertex, int &vertex_index) const = 0;
	virtual void getFirstVertex(hkVector4 &vertex) const;

	virtual void getPlaneEquations(hkRotation const &rotation, hkVector4 const &translation, hkArray<hkVector4> &planes) const
	{
	}

	hkReal getRadius() const
	{
		return m_radius;
	}

	void setRadius(hkReal radius)
	{
		m_radius = radius;
	}

protected:
	HK_FORCE_INLINE hkConvexShape(hkReal radius)
	{
		m_radius = hkMath::max2(radius, 0.0f);
	}

	HK_FORCE_INLINE hkConvexShape(bool finish) :
		hkCollisionSpheresShape(finish)
	{
	}

	HK_FORCE_INLINE hkConvexShape(bool finish, void *user_data) :
		hkCollisionSpheresShape(finish, user_data)
	{
	}

	hkReal m_radius;
};

class hkSphereShape :
	public hkConvexShape
{
public:
	hkSphereShape(hkReal radius);

	hkSphereShape(bool finish) :
		hkConvexShape(finish)
	{
	}

	hkSphereShape(bool finish, void *user_data) :
		hkConvexShape(finish, user_data)
	{
	}

	virtual hkShapeType getPrimaryType() const
	{
		return HK_SHAPE_SPHERE;
	}

	virtual void getAabb(hkTransform const &localToWorld, hkReal tolerance, hkAabb &out) const;
	virtual void getBoundingSphere(hkSphere &sphere) const;
	virtual int castRay(hkVector4 const &from, hkVector4 const &to, hkRayResults &results) const;
	virtual void getCollisionSpheres(hkArray<hkSphere> &spheres) const;
	virtual void getSupportingVertex(hkVector4 const &direction, hkVector4 &vertex, int &vertex_index) const;
};

class hkLineSegmentShape :
	public hkConvexShape
{
public:
	hkLineSegmentShape(hkReal radius, hkVector4 const &bottom, hkVector4 const &top);

	hkLineSegmentShape(bool finish) :
		hkConvexShape(finish)
	{
	}

	hkLineSegmentShape(bool finish, void *user_data) :
		hkConvexShape(finish, user_data)
	{
	}

	virtual hkShapeType getPrimaryType() const
	{
		return HK_SHAPE_LINE_SEGMENT;
	}

	virtual void getAabb(hkTransform const &localToWorld, hkReal tolerance, hkAabb &out) const;
	virtual void getCollisionSpheres(hkArray<hkSphere> &spheres) const;
	virtual void getSupportingVertex(hkVector4 const &direction, hkVector4 &vertex, int &vertex_index) const;

	hkVector4 const &getBottom() const
	{
		return m_bottom;
	}

	hkVector4 const &getTop() const
	{
		return m_top;
	}

protected:
	hkVector4 m_bottom;
	hkVector4 m_top;
};

class hkTriangleShape :
	public hkConvexShape
{
public:
	HK_FORCE_INLINE hkTriangleShape(hkVector4 const &vertex0, hkVector4 const &vertex1, hkVector4 const &vertex2) :
		hkConvexShape(0.0f)
	{
		m_vertices[0] = vertex0;
		m_vertices[1] = vertex1;
		m_vertices[2] = vertex2;
	}

	hkTriangleShape(bool finish) :
		hkConvexShape(finish)
	{
	}

	hkTriangleShape(bool finish, void *user_data) :
		hkConvexShape(finish, user_data)
	{
	}

	virtual hkShapeType getPrimaryType() const
	{
		return HK_SHAPE_TRIANGLE;
	}

	virtual void getAabb(hkTransform const &localToWorld, hkReal tolerance, hkAabb &out) const;
	virtual void getBoundingSphere(hkSphere &sphere) const;
	virtual int castRay(hkVector4 const &from, hkVector4 const &to, hkRayResults &results) const;
	virtual int castAabb(hkVector4 const &from, hkVector4 const &to, hkRotation const &rotation, hkVector4 const &halfExtents, hkRayResults &results) const;
	virtual void getCollisionSpheres(hkArray<hkSphere> &spheres) const;
	virtual void getSupportingVertex(hkVector4 const &direction, hkVector4 &vertex, int &vertex_index) const;
	virtual void getFirstVertex(hkVector4 &vertex) const;
	virtual void getPlaneEquations(hkRotation const &rotation, hkVector4 const &translation, hkArray<hkVector4> &planes) const;

	hkVector4 const &getVertex(int i) const
	{
		return m_vertices[i];
	}

protected:
	hkVector4 m_vertices[3];
	int unknown_40;
};

class hkBoxShape :
	public hkConvexShape
{
public:
	hkBoxShape(hkVector4 const &halfExtent);

	hkBoxShape(bool finish) :
		hkConvexShape(finish)
	{
	}

	hkBoxShape(bool finish, void *user_data) :
		hkConvexShape(finish, user_data)
	{
	}

	virtual hkShapeType getPrimaryType() const
	{
		return HK_SHAPE_BOX;
	}

	virtual void getAabb(hkTransform const &localToWorld, hkReal tolerance, hkAabb &out) const;
	virtual int castRay(hkVector4 const &from, hkVector4 const &to, hkRayResults &results) const;
	virtual int castAabb(hkVector4 const &from, hkVector4 const &to, hkRotation const &rotation, hkVector4 const &halfExtents, hkRayResults &results) const;
	virtual void getCollisionSpheres(hkArray<hkSphere> &spheres) const;
	virtual void getSupportingVertex(hkVector4 const &direction, hkVector4 &vertex, int &vertex_index) const;
	virtual void getPlaneEquations(hkRotation const &rotation, hkVector4 const &translation, hkArray<hkVector4> &planes) const;

	hkVector4 const &getHalfExtent() const
	{
		return m_halfExtent;
	}

protected:
	hkVector4 m_halfExtent;
};

class hkConvexVerticesShape :
	public hkConvexShape
{
public:
	struct FourVectors
	{
		hkVector4 x;
		hkVector4 y;
		hkVector4 z;
	};

	hkConvexVerticesShape(hkReal const *vertices, int stride, int count);

	hkConvexVerticesShape(bool finish) :
		hkConvexShape(finish),
		m_rotatedVertices(finish),
		m_planeEquations(finish)
	{
	}

	hkConvexVerticesShape(bool finish, void *user_data, FourVectors *rotated_vertices, hkVector4 *plane_equations) :
		hkConvexShape(finish, user_data),
		m_rotatedVertices(finish, rotated_vertices),
		m_planeEquations(finish, plane_equations)
	{
	}

	virtual hkShapeType getPrimaryType() const
	{
		return HK_SHAPE_CONVEX_VERTICES;
	}

	virtual void getAabb(hkTransform const &localToWorld, hkReal tolerance, hkAabb &out) const;
	virtual int castRay(hkVector4 const &from, hkVector4 const &to, hkRayResults &results) const;
	virtual void getCollisionSpheres(hkArray<hkSphere> &spheres) const;
	virtual void getSupportingVertex(hkVector4 const &direction, hkVector4 &vertex, int &vertex_index) const;
	virtual void getFirstVertex(hkVector4 &vertex) const;

	hkVector4 m_aabbHalfExtents;
	hkVector4 m_aabbCenter;
	hkInplaceArray<FourVectors, 3> m_rotatedVertices;
	hkArray<hkVector4> m_planeEquations;
};

class hkTransformShape :
	public hkShape
{
public:
	HK_DECLARE_NONVIRTUAL_CLASS_ALLOCATOR(HK_MEMORY_CLASS_CDINFO, hkTransformShape, HK_TRANSFORM_SHAPE_H, 20);

	hkTransformShape(hkShape *child_shape);

	hkTransformShape(bool finish)
	{
	}

	hkTransformShape(bool finish, void *user_data, hkShape *child_shape) :
		hkShape(finish, user_data),
		m_childShape(child_shape)
	{
	}

	virtual ~hkTransformShape();

	virtual hkShapeType getPrimaryType() const
	{
		return HK_SHAPE_TRANSFORM;
	}

	virtual hkShapeType getSecondaryType() const
	{
		return HK_SHAPE_TRANSFORM;
	}

	virtual void getAabb(hkTransform const &localToWorld, hkReal tolerance, hkAabb &out) const;
	virtual void getBoundingSphere(hkSphere &sphere) const;
	virtual void getBoundingSupport(hkVector4 const &direction, hkVector4 &support, hkReal &distance) const;
	virtual int castRay(hkVector4 const &from, hkVector4 const &to, hkRayResults &results) const;
	virtual int castAabb(hkVector4 const &from, hkVector4 const &to, hkRotation const &rotation, hkVector4 const &halfExtents, hkRayResults &results) const;

	hkShape const *getChildShape() const
	{
		return m_childShape;
	}

	hkTransform &getTransform()
	{
		return m_transform;
	}

	hkTransform const &getTransform() const
	{
		return m_transform;
	}

	void setTransform(hkTransform const &transform)
	{
		m_transform = transform;
	}

protected:
	hkShape *m_childShape;
	hkTransform m_transform;
};

class hkShapeCollection :
	public hkShape
{
public:
	struct hkShapeKey
	{
		int index;
		int type;
	};

	typedef char AllocBuffer[HK_GET_SHAPE_BUFFER_SIZE];

	virtual hkShapeType getPrimaryType() const
	{
		return HK_SHAPE_COLLECTION;
	}

	virtual hkShapeType getSecondaryType() const
	{
		return HK_SHAPE_COLLECTION;
	}

	virtual int castRay(hkVector4 const &from, hkVector4 const &to, hkRayResults &results) const;
	virtual int castAabb(hkVector4 const &from, hkVector4 const &to, hkRotation const &rotation, hkVector4 const &halfExtents, hkRayResults &results) const;
	virtual int getNumChildShapes() const = 0;
	virtual hkShapeKey getKeyAt(int i) const = 0;
	virtual hkShape const *getChildShape(hkShapeKey const &key, AllocBuffer &buffer) const = 0;
	virtual int childShapeCastRay(hkShapeKey const &key, hkVector4 const &from, hkVector4 const &to, hkRayResults &results) const;

protected:
	HK_FORCE_INLINE hkShapeCollection()
	{
	}

	HK_FORCE_INLINE hkShapeCollection(bool finish)
	{
	}

	HK_FORCE_INLINE hkShapeCollection(bool finish, void *user_data) :
		hkShape(finish, user_data)
	{
	}
};

class hkListShape :
	public hkShapeCollection
{
public:
	HK_FORCE_INLINE hkListShape(hkShape **child_shapes, int count) :
		hkShapeCollection(false, NULL),
		m_childShapes(child_shapes, count)
	{
	}

	hkListShape(bool finish) :
		hkShapeCollection(finish),
		m_childShapes(finish)
	{
	}

	hkListShape(bool finish, void *user_data, hkShape **const child_shapes) :
		hkShapeCollection(finish, user_data),
		m_childShapes(finish, child_shapes)
	{
	}

	virtual ~hkListShape();

	virtual hkShapeType getPrimaryType() const
	{
		return HK_SHAPE_LIST;
	}

	virtual void getAabb(hkTransform const &localToWorld, hkReal tolerance, hkAabb &out) const;
	virtual int getNumChildShapes() const;
	virtual hkShapeKey getKeyAt(int i) const;
	virtual hkShape const *getChildShape(hkShapeKey const &key, AllocBuffer &buffer) const;

	hkShape const *getChildShape(int i) const
	{
		return m_childShapes[i];
	}

	hkInplaceArray<hkShape *, 4> m_childShapes;
};

class hkBvTreeShape :
	public hkShape
{
public:
	virtual hkShapeType getPrimaryType() const
	{
		return HK_SHAPE_BV_TREE;
	}

	virtual hkShapeType getSecondaryType() const
	{
		return HK_SHAPE_BV_TREE;
	}

	virtual int castAabb(hkVector4 const &from, hkVector4 const &to, hkRotation const &rotation, hkVector4 const &halfExtents, hkRayResults &results) const;
	virtual void querySphere(hkSphere const &sphere, hkArray<hkShapeCollection::hkShapeKey> &hits) const = 0;
	virtual void queryObb(hkTransform const &obbToWorld, hkVector4 const &extent, hkReal tolerance, hkArray<hkShapeCollection::hkShapeKey> &hits) const = 0;
	virtual void queryAabb(hkAabb const &aabb, hkReal tolerance, hkArray<hkShapeCollection::hkShapeKey> &hits) const = 0;

	hkShapeCollection const *getShapeCollection() const
	{
		return m_shapeCollection;
	}

	void setShapeCollection(hkShapeCollection const *shape_collection)
	{
		m_shapeCollection = shape_collection;
	}

protected:
	HK_FORCE_INLINE hkBvTreeShape(hkShapeCollection const *shape_collection) :
		m_shapeCollection(shape_collection)
	{
		m_shapeCollection->addReference();
	}

	HK_FORCE_INLINE hkBvTreeShape(bool finish)
	{
	}

	HK_FORCE_INLINE hkBvTreeShape(bool finish, void *user_data, hkShapeCollection const *shape_collection) :
		hkShape(finish, user_data),
		m_shapeCollection(shape_collection)
	{
	}

	virtual ~hkBvTreeShape()
	{
		m_shapeCollection->removeReference();
	}

	hkShapeCollection const *m_shapeCollection;
};

class hkMoppBvTreeShape :
	public hkBvTreeShape
{
public:
	hkMoppBvTreeShape(hkShapeCollection const *shape_collection, hkMoppCode *code);

	hkMoppBvTreeShape(bool finish) :
		hkBvTreeShape(finish)
	{
	}

	hkMoppBvTreeShape(bool finish, void *user_data, hkShapeCollection *shape_collection, hkMoppCode *code) :
		hkBvTreeShape(finish, user_data, shape_collection)
	{
		m_code = code;
	}

	virtual ~hkMoppBvTreeShape();

	virtual hkShapeType getPrimaryType() const
	{
		return HK_SHAPE_BV_TREE;
	}

	virtual void getAabb(hkTransform const &localToWorld, hkReal tolerance, hkAabb &out) const;
	virtual int castRay(hkVector4 const &from, hkVector4 const &to, hkRayResults &results) const;
	virtual void querySphere(hkSphere const &sphere, hkArray<hkShapeCollection::hkShapeKey> &hits) const;
	virtual void queryObb(hkTransform const &obbToWorld, hkVector4 const &extent, hkReal tolerance, hkArray<hkShapeCollection::hkShapeKey> &hits) const;
	virtual void queryAabb(hkAabb const &aabb, hkReal tolerance, hkArray<hkShapeCollection::hkShapeKey> &hits) const;

protected:
	int unknown_10;
	hkMoppCode *m_code;
};

/* How far the bounds of the tree may be away from the triangles. */
class hkMoppFitToleranceRequirements :
	public hkBaseObject
{
public:
	hkMoppFitToleranceRequirements();

	void setAbsoluteFitToleranceOfTriangles(float tolerance);
	float getAbsoluteFitToleranceOfTriangles() const;
	hkVector4 getAbsoluteFitToleranceOfAxisAlignedTriangles() const;
	float getRelativeFitToleranceOfInternalNodes() const;
	float getAbsoluteFitToleranceOfInternalNodes() const;

protected:
	hkVector4 m_absoluteFitToleranceOfAxisAlignedTriangles;
	float m_relativeFitToleranceOfInternalNodes;
	float m_absoluteFitToleranceOfInternalNodes;
	float m_absoluteFitToleranceOfTriangles;
};

class hkMoppUtility
{
public:
	static hkMoppCode *buildCode(hkShapeCollection const *shape_collection, hkMoppFitToleranceRequirements const &requirements);
};

#endif // __HAVOK_SDK_SHAPES_H__
