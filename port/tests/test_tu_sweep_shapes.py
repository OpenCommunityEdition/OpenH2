"""Check TU sweep construction with isolated collection and reference handling."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


class TUSweep(unittest.TestCase):
    def test_children(self):
        path = "physics/havok_component.cpp"
        source = "\n".join((
            r"""
#include <cassert>
#include <cstddef>
#include <stdexcept>
#include <vector>
#define OPENH2_NATIVE
#define IN_RANGE(i,l,h) ((i)>=(l)&&(i)<=(h))
#define SET_BIT(f,b,v) ((f)=(v))
using real = float;
using hkShapeKey = unsigned long;
enum { HK_SHAPE_BV, HK_SHAPE_TRANSFORM, HK_SHAPE_UTILITY_CONVEX_SWEEP, collection, convex };
static hkShapeKey const HK_INVALID_SHAPE_KEY = ~0UL;
static long live;
static bool fail_list, fail_transform;
struct hkShape
{
	long type;
	mutable long refs = 1;
	explicit hkShape(long t) : type(t) { live++; }
	virtual ~hkShape() { live--; }
	long getType() const { return type; }
	long getReferenceCount() const { return refs; }
	void addReference() const { refs++; }
	void removeReference() const { assert(refs > 0); if (!--refs) delete this; }
};
struct hkShapeCollection : hkShape
{
	struct AllocBuffer {};
	std::vector<hkShape *> members;
	hkShapeCollection() : hkShape(collection) {}
	hkShapeKey getFirstKey() const { return members.empty() ? HK_INVALID_SHAPE_KEY : 0; }
	hkShapeKey getNextKey(hkShapeKey k) const { return k+1 < members.size() ? k+1 : HK_INVALID_SHAPE_KEY; }
	hkShape *getChildShape(hkShapeKey k, AllocBuffer &) const { return members.at(k); }
};
struct hkListShape : hkShapeCollection
{
	hkListShape(hkShape **items, long n)
	{
		if (fail_list)
			throw std::runtime_error("List construction stopped");
		for (long i = 0; i < n; i++)
		{
			items[i]->addReference();
			members.push_back(items[i]);
		}
	}
	~hkListShape() { for (auto *child : members) child->removeReference(); }
};
struct hkTransformShape : hkShape
{
	hkShape const *child;
	explicit hkTransformShape(hkShape const *shape) : hkShape(HK_SHAPE_TRANSFORM), child(shape)
	{
		if (fail_transform)
			throw std::runtime_error("Transform construction stopped");
		child->addReference();
	}
	~hkTransformShape() { child->removeReference(); }
	hkShape const *getChildShape() const { return child; }
	void setTransform(int) {}
	int getTransform() const { return 0; }
};
struct hkConvexShape : hkShape { hkConvexShape() : hkShape(convex) {} };
struct hkConvexSweepShape : hkShape { hkConvexSweepShape() : hkShape(HK_SHAPE_UTILITY_CONVEX_SWEEP) {} };
struct hkRigidBodyCinfo { enum { MOTION_FIXED, MOTION_KEYFRAMED }; };
struct hkRigidBody
{
	hkShape const *shape;
	explicit hkRigidBody(hkShape const *s) : shape(s) { s->addReference(); }
	void removeReference() { shape->removeReference(); shape = nullptr; }
	long getMotionType() const { return 2; }
	auto *getCollidable() { return this; }
	void setShape(hkShape *s) { shape = s; }
	hkShape const *getShape() const { return shape; }
};
static bool havok_can_modify_state() { return true; }
static bool is_havok_convex_shape(hkShape const *s) { return s->type == convex; }
static bool is_havok_shape_collection(hkShape const *s) { return s->type == collection; }
static void calculate_havok_shape_bounding_sphere_radius(hkShape const *, real *a, real *b) { *a = *b = 1; }
static real game_tick_rate() { return 30; }
static struct { bool havok_enable_sweep_shapes; real havok_collision_tolerance; } constants = {true, 0};
static auto *get_havok_constants() { return &constants; }
static hkConvexSweepShape *build_sweep_shape(hkConvexShape const *, hkRigidBody *, real) { return new hkConvexSweepShape; }
struct c_havok_component
{
	bool m_flags = false;
	hkRigidBody *build_sweep_shape(hkRigidBody *, real);
	hkShape const *build_sweep_shape(hkShape const *, hkRigidBody *, real);
};
""",
            section(path, "hkRigidBody *c_havok_component::build_sweep_shape("),
            section(path, "static hkTransformShape *build_sweep_transform("),
            section(path, "hkShape const *c_havok_component::build_sweep_shape("),
            r"""
int main()
{
	hkShapeCollection outer, inner;
	hkShape volume(HK_SHAPE_BV);
	hkConvexShape convex_child;
	hkTransformShape transform(&inner);
	outer.members = {&volume, &convex_child, &transform};
	inner.members.assign(32, &convex_child);
	long before = live;
	c_havok_component component;
	auto build = [&](bool valid) {
		hkRigidBody body(&outer);
		try
		{
			component.build_sweep_shape(&body, 1);
			assert(valid && component.m_flags);
			auto *list = static_cast<hkListShape const *>(body.shape);
			assert(list->members.size() == outer.members.size());
			assert(list->members[0] == &volume);
			assert(list->members[1]->getType() == HK_SHAPE_UTILITY_CONVEX_SWEEP);
			body.removeReference();
			component.m_flags = false;
		}
		catch (std::runtime_error const &)
		{
			assert(!valid && !body.shape && !component.m_flags);
		}
		assert(live == before && volume.refs == 1 && outer.refs == 1);
	};
	build(true);
	fail_list = true;
	build(false);
	fail_list = false;
	fail_transform = true;
	build(false);
	fail_transform = false;
	inner.members.push_back(&convex_child);
	build(false);
	inner.members.pop_back();
	outer.members.resize(33, &convex_child);
	build(false);
	outer.members.pop_back();
	build(true);
}
""",
        ))
        for checks in ("#define DEBUG\n#define match_assert(f,l,x) assert(x)", "#define match_assert(...) ((void)0)"):
            with self.subTest(checks=checks):
                run_probe(checks + "\n" + source)
