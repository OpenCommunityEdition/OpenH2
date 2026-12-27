#pragma once

// Values tested by the Halo shape classifiers and material lookup. Names
// within the adjacent collection and primitive ranges are provisional.
enum hkShapeType
{
	HK_SHAPE_CONVEX = 1,
	HK_SHAPE_COLLECTION = 2,
	HK_SHAPE_BV_TREE = 3,
	HK_SHAPE_SPHERE = 4,
	HK_SHAPE_TRIANGLE = 5,
	HK_SHAPE_BOX = 6,
	HK_SHAPE_CAPSULE = 7,
	HK_SHAPE_CONVEX_VERTICES = 8,
	HK_SHAPE_MULTI_SPHERE = 9,
	HK_SHAPE_LIST = 10,
	HK_SHAPE_TRIANGLE_COLLECTION = 11,
	HK_SHAPE_BV = 17,
	HK_SHAPE_MOPP = 19,
	HK_SHAPE_TRANSFORM = 21,
	HK_SHAPE_UTILITY_CONVEX_SWEEP = 23,
	HK_SHAPE_COLLISION_SURFACE = 24
};

// Only the slots and fields observed in calls from game code are declared.
class hkShape
{
public:
	virtual void unknown_slot_00() = 0;
	virtual void unknown_slot_08() = 0;
	virtual void unknown_slot_10() = 0;
	virtual void unknown_slot_18() = 0;
	virtual void unknown_slot_20() = 0;
	virtual hkShapeType getType() const = 0;
};

class hkShapeCollection : public hkShape
{
public:
	typedef byte AllocBuffer[256];

	virtual void unknown_slot_30() = 0;
	virtual void unknown_slot_38() = 0;
	virtual void unknown_slot_40() = 0;
	virtual void unknown_slot_48() = 0;
	virtual long getNumChildShapes() const = 0;
	virtual unsigned long getFirstKey() const = 0;
	virtual void unknown_slot_60() = 0;
	virtual hkShape const *getChildShape(unsigned long key, AllocBuffer &buffer) const = 0;
};

// BV, MOPP and transform shapes all access their child at the same offset.
class s_havok_child_shape_layout : public hkShape
{
public:
	byte unknown08[0x10];
	hkShape const *child;
};
static_assert(offsetof(s_havok_child_shape_layout, child) == 0x18);

bool is_havok_shape_collection(hkShape const *shape);
bool is_havok_convex_shape(hkShape const *shape);
