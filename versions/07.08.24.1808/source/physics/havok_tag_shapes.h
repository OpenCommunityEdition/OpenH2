#ifndef __HAVOK_TAG_SHAPES_H__
#define __HAVOK_TAG_SHAPES_H__
#pragma once

/* Bungie's copy of the SDK gives the arrays and shapes constructors for objects that were loaded with a tag: they set the
   virtual table, and with a second argument the pointers, and leave everything else alone. SDK 2.3.0 does not have them.
   This header takes the place of the SDK's headers, whose include guards it has, and comes before any other Havok header. */
#define HKBASE_HKARRAY_H
#define HK_COLLIDE2_SHAPE_H
#define HK_COLLIDE2_COLLISION_SPHERES_SHAPE_H
#define HK_COLLIDE2_CONVEX_SHAPE_H
#define HK_COLLIDE2_SPHERE_SHAPE_H
#define HK_COLLIDE2_LINE_SEGMENT_SHAPE_H
#define HK_COLLIDE2_BOX_SHAPE_H
#define HK_COLLIDE2_TRIANGLE_SHAPE_H
#define HK_COLLIDE2_CONVEX_VERTICES_SHAPE_H
#define HK_COLLIDE2_MULTI_SPHERE_SHAPE_H
#define HK_COLLIDE2_TRANSFORM_SHAPE_H
#define HK_COLLIDE2_SHAPE_COLLECTION_H
#define HK_COLLIDE2_LIST_SHAPE_H
#define HK_COLLIDE2_BV_SHAPE_H
#define HK_COLLIDE2_BV_TREE_SHAPE_H
#define HK_COLLIDE2_MOPP_BV_TREE_SHAPE_H
#define HK_COLLIDE2_PHANTOM_SHAPE_H

/* ---------- arrays */

template <typename T>
class hkArray
{
public:
	hkArray();

	hkArray(bool finish)
	{
	}

	hkArray(bool finish, T *data) :
		m_data(data)
	{
	}

	hkArray(T *data, int size, int capacity) :
		m_data(data),
		m_size(size),
		m_capacityAndDeallocateFlag(capacity | DONT_DEALLOCATE_DATA_MASK)
	{
	}

	~hkArray()
	{
		releaseMemory();
	}

	T &operator[](int i);
	T const &operator[](int i) const;
	void setSize(int n);

	int getSize() const
	{
		return m_size;
	}

	int getCapacity() const
	{
		return m_capacityAndDeallocateFlag & CAPACITY_MASK;
	}

#ifdef TAG_BUILD
	T *begin()
	{
		return m_data;
	}

	void swap(hkArray<T> &array)
	{
		T *data = m_data;
		m_data = array.m_data;
		array.m_data = data;
		int size = m_size;
		m_size = array.m_size;
		array.m_size = size;
		int capacity_and_flag = m_capacityAndDeallocateFlag;
		m_capacityAndDeallocateFlag = array.m_capacityAndDeallocateFlag;
		array.m_capacityAndDeallocateFlag = capacity_and_flag;
	}

	static __forceinline void copy(T *destination, T const *source, int count)
	{
		for (int index = 0; index < count; index++)
		{
			destination[index] = source[index];
		}
	}
#endif

protected:
	enum
	{
		CAPACITY_MASK = unsigned(-1) >> 1,
		DONT_DEALLOCATE_DATA_MASK = ~CAPACITY_MASK
	};

	void releaseMemory();

	T *m_data;
	int m_size;
	int m_capacityAndDeallocateFlag;
};

template <typename T, unsigned N>
class hkInplaceArray :
	public hkArray<T>
{
public:
	hkInplaceArray(bool finish) :
		hkArray<T>(finish)
	{
	}

	hkInplaceArray(bool finish, T *data) :
		hkArray<T>(finish, data)
	{
	}

	explicit hkInplaceArray(int size) :
		hkArray<T>(m_storage, size, N)
	{
	}

	hkInplaceArray(T *data, int size, int capacity) :
		hkArray<T>(data, size, capacity)
	{
	}

	~hkInplaceArray()
	{
	}

	static bool useInternalStorage(int size)
	{
		return N >= size;
	}

	bool usesInternalStorage()
	{
		return useInternalStorage(getCapacity());
	}

	T *getInternalStorage()
	{
		return m_storage;
	}

protected:
	T m_storage[N];
};

/* ---------- headers */

#include "physics/havok_math.h"

#include <hkbase/hkBase.h>
#include <hkbase/baseobject/hkSerializable.h>
#include <hkmath2/basetypes/hkSphere.h>
#include <hkcollide2/shape/hkShapeType.h>
#include <hkcollide2/shape/hkCdVertex.h>
#include <hkcollide2/algorithms/mopp/code/hkMoppCode.h>

/* ---------- forward declarations */

class hkAabb;
class hkCdBody;
class hkCollidable;
class hkRayHitCollector;
struct hkCollisionInput;
struct hkShapeRayCastInput;
struct hkShapeRayCastOutput;
#ifdef TAG_BUILD
struct hkConvexVerticesShapeCinfo;
#endif

typedef hkUint16 hkVertexId;
typedef hkUint32 hkShapeKey;

#ifdef TAG_BUILD
extern hkReal hkConvexShapeDefaultRadius;
#endif

/* ---------- shapes */

class hkShape :
	public hkSerializable
{
public:
	HK_DECLARE_CLASS_ALLOCATOR(HK_MEMORY_CLASS_CDINFO);

	hkShape() :
		m_userData(0)
	{
	}

	virtual hkShapeType getType() const = 0;
	virtual void getAabb(hkTransform const &localToWorld, hkReal tolerance, hkAabb &out) const = 0;
	virtual hkReal getMaximumProjection(hkVector4 const &direction) const;

	hkInt32 getUserData() const
	{
		return m_userData;
	}

	void setUserData(hkInt32 data)
	{
		m_userData = data;
	}

	virtual hkBool castRay(hkShapeRayCastInput const &input, hkShapeRayCastOutput &output) const = 0;
	virtual void castRayWithCollector(hkShapeRayCastInput const &input, hkCdBody const &cdBody, hkRayHitCollector &collector) const = 0;
	virtual hkClass const *getClass() const;

protected:
	hkShape(bool finish, void *user_data) :
		m_userData((hkInt32)user_data)
	{
	}

	hkInt32 m_userData;
};

class hkSphereRepShape :
	public hkShape
{
public:
	struct hkCollisionSpheresInfo
	{
		int m_numSpheres;
		hkBool m_useBuffer;
		int m_sphereStriding;
	};

	virtual void getCollisionSpheresInfo(hkCollisionSpheresInfo &infoOut) const = 0;
	virtual hkSphere const *getCollisionSpheres(hkSphere *sphereBuffer) const = 0;
	virtual hkClass const *getClass() const;

protected:
	hkSphereRepShape() :
		hkShape()
	{
	}

	hkSphereRepShape(bool finish)
	{
	}

	hkSphereRepShape(bool finish, void *user_data) :
		hkShape(finish, user_data)
	{
	}
};

class hkConvexShape :
	public hkSphereRepShape
{
public:
	virtual void getSupportingVertex(hkVector4 const &direction, hkCdVertex &supportingVertexOut) const = 0;
	virtual void convertVertexIdsToVertices(hkVertexId const *ids, int numIds, hkCdVertex *vertixArrayOut) const = 0;
	virtual void getFirstVertex(hkVector4 &v) const = 0;

	virtual int getNumVertices() const
	{
		return -1;
	}

	virtual hkShapeType getType() const;
	virtual hkReal getMaximumProjection(hkVector4 const &direction) const;
	virtual void castRayWithCollector(hkShapeRayCastInput const &input, hkCdBody const &cdBody, hkRayHitCollector &collector) const;
	virtual hkBool castRay(hkShapeRayCastInput const &input, hkShapeRayCastOutput &output) const = 0;
	virtual hkClass const *getClass() const;

#ifdef TAG_BUILD
	void setRadius(hkReal radius)
	{
		m_radius = radius;
	}
#endif

protected:
#ifdef TAG_BUILD
	hkConvexShape(hkReal radius)
	{
		m_radius = radius;
	}

#endif
	hkConvexShape(bool finish) :
		hkSphereRepShape(finish)
	{
	}

	hkConvexShape(bool finish, void *user_data) :
		hkSphereRepShape(finish, user_data)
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

	virtual void getSupportingVertex(hkVector4 const &direction, hkCdVertex &supportingVertex) const;
	virtual void convertVertexIdsToVertices(hkVertexId const *ids, int numIds, hkCdVertex *verticesOut) const;
	virtual void getFirstVertex(hkVector4 &v) const;
	virtual int getNumVertices() const;
	virtual void getCollisionSpheresInfo(hkCollisionSpheresInfo &infoOut) const;
	virtual hkSphere const *getCollisionSpheres(hkSphere *sphereBuffer) const;
	void getAabb(hkTransform const &localToWorld, hkReal tolerance, hkAabb &out) const;
	virtual hkShapeType getType() const;
	virtual hkBool castRay(hkShapeRayCastInput const &input, hkShapeRayCastOutput &results) const;
	virtual hkClass const *getClass() const;
};

class hkCapsuleShape :
	public hkConvexShape
{
public:
	hkCapsuleShape(hkVector4 const &vertexA, hkVector4 const &vertexB, hkReal radius);

	hkCapsuleShape(bool finish) :
		hkConvexShape(finish)
	{
	}

	hkCapsuleShape(bool finish, void *user_data) :
		hkConvexShape(finish, user_data)
	{
	}

	void getSupportingVertex(hkVector4 const &direction, hkCdVertex &supportingVertex) const;
	virtual void convertVertexIdsToVertices(hkVertexId const *ids, int numIds, hkCdVertex *verticesOut) const;
	virtual void getFirstVertex(hkVector4 &v) const;
	virtual int getNumVertices() const;
	virtual void getCollisionSpheresInfo(hkCollisionSpheresInfo &infoOut) const;
	virtual hkSphere const *getCollisionSpheres(hkSphere *sphereBuffer) const;
	virtual hkBool castRay(hkShapeRayCastInput const &input, hkShapeRayCastOutput &results) const;
	void getAabb(hkTransform const &localToWorld, hkReal tolerance, hkAabb &out) const;
	virtual hkShapeType getType() const;
	virtual hkClass const *getClass() const;

protected:
	hkSphere m_vertexA;
	hkSphere m_vertexB;
};

class hkBoxShape :
	public hkConvexShape
{
public:
#ifdef TAG_BUILD
	hkBoxShape(hkVector4 const &halfExtents, hkReal radius = hkConvexShapeDefaultRadius);
#endif
	hkBoxShape(bool finish) :
		hkConvexShape(finish)
	{
	}

	hkBoxShape(bool finish, void *user_data) :
		hkConvexShape(finish, user_data)
	{
	}

	void getSupportingVertex(hkVector4 const &dir, hkCdVertex &supportingVertexOut) const;
	virtual void convertVertexIdsToVertices(hkVertexId const *ids, int numIds, hkCdVertex *verticesOut) const;
	virtual void getFirstVertex(hkVector4 &v) const;
	virtual void getCollisionSpheresInfo(hkCollisionSpheresInfo &infoOut) const;
	virtual hkSphere const *getCollisionSpheres(hkSphere *sphereBuffer) const;
	void getAabb(hkTransform const &localToWorld, hkReal tolerance, hkAabb &out) const;
	virtual hkBool castRay(hkShapeRayCastInput const &input, hkShapeRayCastOutput &results) const;
	virtual hkShapeType getType() const;
	virtual hkClass const *getClass() const;

protected:
	hkVector4 m_halfExtents;
};

class hkTriangleShape :
	public hkConvexShape
{
public:
#ifdef TAG_BUILD
	hkTriangleShape(hkVector4 const &v0, hkVector4 const &v1, hkVector4 const &v2) :
		hkConvexShape(hkConvexShapeDefaultRadius)
	{
		m_vertexA = v0;
		m_vertexB = v1;
		m_vertexC = v2;
	}
#endif
	hkTriangleShape(bool finish) :
		hkConvexShape(finish)
	{
	}

	hkTriangleShape(bool finish, void *user_data) :
		hkConvexShape(finish, user_data)
	{
	}

	virtual void getSupportingVertex(hkVector4 const &direction, hkCdVertex &supportingVertex) const;
	virtual void convertVertexIdsToVertices(hkVertexId const *ids, int numIds, hkCdVertex *verticesOut) const;
	virtual void getFirstVertex(hkVector4 &v) const;
	virtual int getNumVertices() const;
	virtual void getCollisionSpheresInfo(hkCollisionSpheresInfo &infoOut) const;
	virtual hkSphere const *getCollisionSpheres(hkSphere *sphereBuffer) const;
	void getAabb(hkTransform const &localToWorld, hkReal tolerance, hkAabb &out) const;
	virtual hkBool castRay(hkShapeRayCastInput const &input, hkShapeRayCastOutput &results) const;
	virtual hkShapeType getType() const;
	virtual hkClass const *getClass() const;

protected:
	hkVector4 m_vertexA;
	hkVector4 m_vertexB;
	hkVector4 m_vertexC;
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

#ifdef TAG_BUILD
	hkConvexVerticesShape(hkConvexVerticesShapeCinfo const &cinfo);
#endif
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

	virtual void getSupportingVertex(hkVector4 const &direction, hkCdVertex &supportingVertex) const;
	virtual void convertVertexIdsToVertices(hkVertexId const *ids, int numIds, hkCdVertex *verticesOut) const;
	virtual void getFirstVertex(hkVector4 &v) const;
	virtual void getCollisionSpheresInfo(hkCollisionSpheresInfo &infoOut) const;
	virtual hkSphere const *getCollisionSpheres(hkSphere *sphereBuffer) const;
	virtual void getAabb(hkTransform const &localToWorld, hkReal tolerance, hkAabb &out) const;
	virtual hkBool castRay(hkShapeRayCastInput const &input, hkShapeRayCastOutput &results) const;
	virtual hkShapeType getType() const;
	virtual hkClass const *getClass() const;

	hkVector4 m_aabbHalfExtents;
	hkVector4 m_aabbCenter;
	hkInplaceArray<FourVectors, 3> m_rotatedVertices;
	int m_numVertices;
	hkArray<hkVector4> m_planeEquations;
};

class hkMultiSphereShape :
	public hkSphereRepShape
{
public:
	enum
	{
		MAX_SPHERES = 8
	};

	hkMultiSphereShape(bool finish) :
		hkSphereRepShape()
	{
	}

	hkMultiSphereShape(hkVector4 const *spheres, int numSpheres);

	hkMultiSphereShape(bool finish, void *user_data) :
		hkSphereRepShape(finish, user_data)
	{
	}

	virtual void getCollisionSpheresInfo(hkCollisionSpheresInfo &infoOut) const;
	virtual hkSphere const *getCollisionSpheres(hkSphere *sphereBuffer) const;
	virtual hkShapeType getType() const;
	virtual void getAabb(hkTransform const &localToWorld, hkReal tolerance, hkAabb &out) const;
	virtual hkBool castRay(hkShapeRayCastInput const &input, hkShapeRayCastOutput &results) const;
	virtual void castRayWithCollector(hkShapeRayCastInput const &input, hkCdBody const &cdBody, hkRayHitCollector &collector) const;
	virtual hkClass const *getClass() const;

protected:
	int m_numSpheres;
	hkVector4 m_spheres[MAX_SPHERES];
};

class hkTransformShape :
	public hkShape
{
public:
	/* The assert of the allocator is on line 22 of the SDK's header. */
#pragma push_macro("HK_ASSERT")
#ifdef HK_DEBUG
#undef HK_ASSERT
#define HK_ASSERT(id, expression) \
	HK_MULTILINE_MACRO_BEGIN \
		if (!(expression)) \
		{ \
			hkError::getInstance().assertMessage("Assert failed", id, #expression, \
				"e:\\h2v\\main\\external_libraries\\havok2\\sdk\\include\\hkcollide2\\shape\\transform\\hkTransformShape.h", 22); \
		} \
	HK_MULTILINE_MACRO_END
#endif
	HK_DECLARE_NONVIRTUAL_CLASS_ALLOCATOR(HK_MEMORY_CLASS_CDINFO, hkTransformShape);
#pragma pop_macro("HK_ASSERT")

	hkTransformShape(hkShape const *childShape);

	hkTransformShape(bool finish) :
		hkShape()
	{
	}

	hkTransformShape(bool finish, void *user_data, hkShape *child_shape) :
		hkShape(finish, user_data),
		m_childShape(child_shape)
	{
	}

	~hkTransformShape();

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

	void getAabb(hkTransform const &localToWorld, hkReal tolerance, hkAabb &out) const;
	virtual hkReal getMaximumProjection(hkVector4 const &direction) const;
	virtual hkShapeType getType() const;
	virtual hkBool castRay(hkShapeRayCastInput const &input, hkShapeRayCastOutput &results) const;
	virtual void castRayWithCollector(hkShapeRayCastInput const &input, hkCdBody const &cdBody, hkRayHitCollector &collector) const;
	virtual hkClass const *getClass() const;

protected:
	hkShape const *m_childShape;
	hkTransform m_transform;
};

class hkShapeCollection :
	public hkShape
{
public:
	enum
	{
		HK_GET_SHAPE_BUFFER_SIZE = 256
	};

	typedef char HK_ALIGNED_VARIABLE(AllocBuffer[HK_GET_SHAPE_BUFFER_SIZE], 16);

	hkShapeCollection(bool finish) :
		hkShape()
	{
	}

	hkShapeCollection(bool finish, void *user_data) :
		hkShape(finish, user_data)
	{
	}

	virtual int getNumChildShapes() const;
	virtual hkShapeKey getFirstKey() const = 0;
	virtual hkShapeKey getNextKey(hkShapeKey oldKey) const = 0;
	virtual hkShape const *getChildShape(hkShapeKey key, AllocBuffer &buffer) const = 0;

	virtual hkUint32 getCollisionFilterInfo(hkShapeKey key) const
	{
		return 0;
	}

	virtual hkBool castRay(hkShapeRayCastInput const &input, hkShapeRayCastOutput &results) const;
	virtual void castRayWithCollector(hkShapeRayCastInput const &input, hkCdBody const &cdBody, hkRayHitCollector &collector) const;
	virtual void getAabb(hkTransform const &localToWorld, hkReal tolerance, hkAabb &out) const;
	virtual hkReal getMaximumProjection(hkVector4 const &direction) const;
	virtual hkShapeType getType() const;
	virtual hkClass const *getClass() const;
};

class hkListShape :
	public hkShapeCollection
{
public:
	struct ChildInfo
	{
		hkShape *m_shape;
		hkUint32 m_collisionFilterInfo;
	};

#ifdef TAG_BUILD
	hkListShape(hkShape *shapeArray[], int numShapes);
#endif
	hkListShape(bool finish) :
		hkShapeCollection(finish),
		m_childInfo(finish)
	{
	}

	hkListShape(bool finish, void *user_data, ChildInfo *child_info) :
		hkShapeCollection(finish, user_data),
		m_childInfo(finish, child_info)
	{
	}

	hkListShape(bool finish, void *user_data, long shape_count, ChildInfo *child_info) :
		hkShapeCollection(finish, user_data),
		m_childInfo(child_info, shape_count, shape_count)
	{
	}

	~hkListShape();

	virtual int getNumChildShapes() const;
	virtual hkShapeKey getFirstKey() const;
	virtual hkShapeKey getNextKey(hkShapeKey oldKey) const;
	virtual hkUint32 getCollisionFilterInfo(hkShapeKey key) const;
	virtual hkShape const *getChildShape(hkShapeKey key, AllocBuffer &buffer) const;
	hkShape const *getChildShape(int index) const;
	virtual hkShape const *acquireChildShape(hkShapeKey key);
	virtual void releaseChildShape(hkShapeKey key);
	virtual void getAabb(hkTransform const &localToWorld, hkReal tolerance, hkAabb &out) const;
	virtual hkShapeType getType() const;
	virtual hkClass const *getClass() const;

	hkInplaceArray<ChildInfo, 4> m_childInfo;
};

class hkBvShape :
	public hkShape
{
public:
	hkBvShape(bool finish) :
		hkShape()
	{
	}

	hkBvShape(bool finish, void *user_data, hkShape const *bounding_volume_shape, hkShape const *child_shape) :
		hkShape(finish, user_data)
	{
		m_boundingVolumeShape = bounding_volume_shape;
		m_childShape = child_shape;
	}

	~hkBvShape()
	{
		m_childShape->removeReference();
		m_boundingVolumeShape->removeReference();
	}

	hkShape const *getBoundingVolumeShape() const
	{
		return m_boundingVolumeShape;
	}

	virtual hkBool castRay(hkShapeRayCastInput const &input, hkShapeRayCastOutput &results) const;
	virtual void castRayWithCollector(hkShapeRayCastInput const &input, hkCdBody const &cdBody, hkRayHitCollector &collector) const;
	virtual void getAabb(hkTransform const &localToWorld, hkReal tolerance, hkAabb &out) const;
	virtual hkShapeType getType() const;
	virtual hkClass const *getClass() const;

	hkShape const *m_boundingVolumeShape;
	hkShape const *m_childShape;
};

class hkBvTreeShape :
	public hkShape
{
public:
	virtual void querySphere(hkSphere const &sphereQuery, hkArray<hkShapeKey> &hits) const = 0;
	virtual void queryObb(hkTransform const &obbTransform, hkVector4 const &obbExtent, hkReal tolerance, hkArray<hkShapeKey> &hits) const = 0;
	virtual void queryAabb(hkAabb const &aabb, hkArray<hkShapeKey> &hits) const = 0;

	hkShapeCollection const *getShapeCollection() const
	{
		return m_shapeCollection;
	}

	virtual hkShapeType getType() const;
	virtual hkClass const *getClass() const;

protected:
	hkBvTreeShape(bool finish) :
		hkShape()
	{
	}

	hkBvTreeShape(bool finish, void *user_data, hkShapeCollection const *shape_collection) :
		hkShape(finish, user_data),
		m_shapeCollection(shape_collection)
	{
	}

	virtual ~hkBvTreeShape()
	{
		m_shapeCollection->removeReference();
	}

public:
	hkShapeCollection const *m_shapeCollection;
};

class hkMoppBvTreeShape :
	public hkBvTreeShape
{
public:
#ifdef TAG_BUILD
	hkMoppBvTreeShape(hkShapeCollection const *shapeCollection, hkMoppCode const *code);
#endif
	hkMoppBvTreeShape(bool finish) :
		hkBvTreeShape(finish)
	{
	}

	hkMoppBvTreeShape(bool finish, void *user_data, hkShapeCollection const *shape_collection, hkMoppCode const *code) :
		hkBvTreeShape(finish, user_data, shape_collection)
	{
		m_code = code;
	}

	virtual ~hkMoppBvTreeShape();

	virtual void querySphere(hkSphere const &sphere, hkArray<hkShapeKey> &hits) const;
	virtual void queryObb(hkTransform const &BvToWorld, hkVector4 const &extent, hkReal tolerance, hkArray<hkShapeKey> &hits) const;
	virtual void queryAabb(hkAabb const &aabb, hkArray<hkShapeKey> &hits) const;
	virtual void getAabb(hkTransform const &localToWorld, hkReal tolerance, hkAabb &out) const;
	virtual hkBool castRay(hkShapeRayCastInput const &input, hkShapeRayCastOutput &results) const;
	virtual void castRayWithCollector(hkShapeRayCastInput const &input, hkCdBody const &cdBody, hkRayHitCollector &collector) const;
	virtual hkShapeType getType() const;
	virtual hkClass const *getClass() const;

protected:
	hkMoppCode const *m_code;
};

class hkPhantomCallbackShape :
	public hkShape
{
public:
	hkPhantomCallbackShape(bool finish) :
		hkShape()
	{
	}

	hkPhantomCallbackShape(bool finish, void *user_data) :
		hkShape(finish, user_data)
	{
	}

	virtual void phantomEnterEvent(hkCollidable const *phantomColl, hkCollidable const *otherColl, hkCollisionInput const &env) = 0;
	virtual void phantomLeaveEvent(hkCollidable const *phantomColl, hkCollidable const *otherColl) = 0;
	virtual hkBool castRay(hkShapeRayCastInput const &input, hkShapeRayCastOutput &results) const;
	virtual void castRayWithCollector(hkShapeRayCastInput const &input, hkCdBody const &cdBody, hkRayHitCollector &collector) const;
	virtual void getAabb(hkTransform const &localToWorld, hkReal tolerance, hkAabb &out) const;
	virtual hkShapeType getType() const;
	virtual hkClass const *getClass() const;
};

/* ---------- inline code */

/* The asserts of the arrays are on lines 14 and 21 of the SDK's hkArray.inl. */
#ifdef DEBUG
#define HK_ARRAY_ASSERT(line, id, expression) \
	HK_MULTILINE_MACRO_BEGIN \
		if (!(expression)) \
		{ \
			hkError::getInstance().assertMessage("Assert failed", id, #expression, \
				"e:\\h2v\\main\\external_libraries\\havok2\\sdk\\include\\hkbase/htl/hkArray.inl", line); \
		} \
	HK_MULTILINE_MACRO_END
#else
#define HK_ARRAY_ASSERT(line, id, expression)
#endif

template <typename T>
inline T &hkArray<T>::operator[](int i)
{
	HK_ARRAY_ASSERT(14, 0x394e9c6c, i >= 0 && i < m_size);
	return m_data[i];
}

template <typename T>
inline T const &hkArray<T>::operator[](int i) const
{
	HK_ARRAY_ASSERT(21, 0x264718f3, i >= 0 && i < m_size);
	return m_data[i];
}

#undef HK_ARRAY_ASSERT

template <typename T>
inline void hkArray<T>::releaseMemory()
{
	if ((m_capacityAndDeallocateFlag & DONT_DEALLOCATE_DATA_MASK) == 0)
	{
		hkDeallocateChunk<T>(m_data, getCapacity(), HK_MEMORY_CLASS_ARRAY);
	}
}

inline hkShape const *hkListShape::getChildShape(int index) const
{
	return m_childInfo[index].m_shape;
}

#endif // __HAVOK_TAG_SHAPES_H__
