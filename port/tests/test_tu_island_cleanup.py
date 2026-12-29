"""Run TU island cleanup with isolated entity lists."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


class TUIslandCleanup(unittest.TestCase):
    def test_cleanup(self):
        source = "\n".join((
            r"""
#include <cassert>
#include <cstddef>
#include <stdexcept>
#include <vector>
#define OPENH2_NATIVE
#define IN_RANGE(n,a,b) ((n)>=(a) && (n)<=(b))
#define NUMBEROF(a) (sizeof(a)/sizeof(a[0]))
#define TEST_FLAG(mask,bit) ((mask)&(1U<<(bit)))
#define DATUM_GET(data,index,type) (&headers[index])
#define error(...) ((void)0)
enum { _object_mask_biped = 1, _object_mask_machine = 2, _object_dynamic_simulation_disabled_bit = 0 };
template<class T> struct hkArray : std::vector<T>
{
	long getSize() const { return (long)this->size(); }
};
struct hkEntity
{
	long index;
	bool isFixed() const { return false; }
	long get_object_index() const { return index; }
};
struct hkSimulationIsland
{
	hkArray<hkEntity *> entities;
	auto &getEntities() { return entities; }
};
struct s_havok_simulation_island : hkSimulationIsland { bool requires_cleanup; };
struct
{
	hkArray<hkSimulationIsland *> active, inactive;
	auto &getActiveSimulationIslands() { return active; }
	auto &getInactiveSimulationIslands() { return inactive; }
} world;
static auto *g_havok_world = &world;
static struct { bool simulation_island_requiring_cleanup; } g_havok_simulation_island_cleanup_globals;
static struct { bool garbage_collection_locked; } g_havok_globals;
static hkEntity entities[258];
static struct object_header_datum { long type; } headers[258];
struct flags { void set(long, bool) { assert(false); } };
static struct object_datum { struct { flags physics_flags; } object; } objects[258];
static bool game_in_editor() { return false; }
static long havok_entity_get_havok_component_index(hkEntity *entity) { return entity->index; }
static hkEntity *havok_component_get(long index) { return &entities[index]; }
static object_datum *object_get(long index) { return &objects[index]; }
static bool simulation_query_object_is_predicted(long) { return false; }
static void havok_object_rebuild(long) { assert(false); }
static long deleted, reset, first_delete;
static void havok_object_delete(long i) { assert(i == first_delete + deleted); }
static void object_delete(long i) { assert(i == first_delete + deleted); deleted++; }
static void object_disconnect_from_physics(long i) { assert(i == 129 + reset); }
static void object_reconnect_to_physics(long i) { assert(i == 129 + reset); reset++; }
""",
            section("physics/havok.cpp", "bool havok_garbage_collection_locked()"),
            section("physics/havok.cpp", "void havok_garbage_collection_lock(bool lock)"),
            section("physics/havok_memory_cleanup.cpp", "void havok_simulation_island_cleanup_resources()"),
            r"""
int main()
{
	s_havok_simulation_island island;
	world.inactive.push_back(&island);
	auto &pending = g_havok_simulation_island_cleanup_globals.simulation_island_requiring_cleanup;
	for (long i = 0; i < 258; i++)
	{
		entities[i].index = i;
		headers[i].type = i < 129 ? 2 : 0;
	}
	auto run = [&](long deletes, long resets, bool accepted) {
		deleted = reset = 0;
		island.requires_cleanup = pending = true;
		island.entities.clear();
		for (long i = 0; i < deletes; i++)
			island.entities.push_back(&entities[i]);
		for (long i = 0; i < resets; i++)
			island.entities.push_back(&entities[129 + i]);
		island.entities.push_back(island.entities.front());
		try { havok_simulation_island_cleanup_resources(); assert(accepted); }
		catch (std::runtime_error const &) { assert(!accepted); }
		assert(!havok_garbage_collection_locked());
		assert(island.requires_cleanup == !accepted && pending == !accepted);
		if (!accepted)
			assert(!deleted && !reset);
		if (accepted)
		{
			assert(deleted == deletes && reset == resets);
			havok_simulation_island_cleanup_resources();
			assert(deleted == deletes && reset == resets);
		}
	};
	run(1, 1, true);
	run(129, 1, false);
	run(1, 129, false);
	island.entities.resize(2);
	havok_simulation_island_cleanup_resources();
	assert(!pending && !island.requires_cleanup && deleted == 1 && reset == 1);
	world.inactive.clear();
	world.active.push_back(&island);
	run(128, 128, true);
	first_delete = 129;
	deleted = reset = 0;
	island.requires_cleanup = pending = true;
	island.entities.clear();
	island.entities.push_back(&entities[129]);
	island.entities.push_back(&entities[130]);
	island.entities.push_back(&entities[129]);
	havok_simulation_island_cleanup_resources();
	assert(!havok_garbage_collection_locked() && !pending && !island.requires_cleanup);
	assert(deleted == 2 && !reset);
}
""",
        ))
        for checks in ("#define DEBUG\n#define match_assert(f,l,x) assert(x)", "#define match_assert(...) ((void)0)"):
            with self.subTest(checks=checks):
                run_probe(checks + "\n" + source)
