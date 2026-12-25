#ifndef HK_COLLIDE2_SHAPE_COLLECTION_H
#define HK_COLLIDE2_SHAPE_COLLECTION_H
#pragma once

/* ---------- headers */

#include "physics/havok_math.h"

#include <hkcollide2/shape/hkShape.h>

/* ---------- classes */

/* Bungie's copy of the SDK gives hkShapeCollection a constructor for shapes loaded with a tag, which SDK 2.3.0 lacks. */
class hkShapeCollection :
	public hkShape
{
public:
	enum
	{
		HK_GET_SHAPE_BUFFER_SIZE = 256
	};

	typedef char HK_ALIGNED_VARIABLE(AllocBuffer[HK_GET_SHAPE_BUFFER_SIZE], 16);

	hkShapeCollection() :
		hkShape()
	{
	}

	hkShapeCollection(bool finish) :
		hkShape()
	{
	}

	virtual int getNumChildShapes() const;
	virtual hkShapeKey getFirstKey() const = 0;
	virtual hkShapeKey getNextKey(hkShapeKey old_key) const = 0;
	virtual hkShape const *getChildShape(hkShapeKey key, AllocBuffer &buffer) const = 0;

	virtual hkUint32 getCollisionFilterInfo(hkShapeKey key) const
	{
		return 0;
	}

	virtual hkBool castRay(hkShapeRayCastInput const &input, hkShapeRayCastOutput &results) const;
	virtual void castRayWithCollector(hkShapeRayCastInput const &input, hkCdBody const &body, hkRayHitCollector &collector) const;
	virtual void getAabb(hkTransform const &local_to_world, hkReal tolerance, hkAabb &out) const;
	virtual hkReal getMaximumProjection(hkVector4 const &direction) const;
	virtual hkShapeType getType() const;
	virtual hkClass const *getClass() const;
};

#endif // HK_COLLIDE2_SHAPE_COLLECTION_H
