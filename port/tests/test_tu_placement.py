"""Exercise the TU placement flags and name list with isolated game state."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


class TUPlacement(unittest.TestCase):
    def test_placement(self):
        placement = "objects/object_placement.cpp"
        objects = "objects/objects.cpp"
        run_probe("\n".join((
            r"""
#include <assert.h>
#include <stddef.h>
#include <stdexcept>
#define OPENH2_NATIVE
#define match_assert(...) ((void)0)
typedef unsigned char byte;
typedef long e_object_type;
enum { NONE = -1, _object_type_biped = 0, NUMBER_OF_OBJECT_TYPES = 13 };
""",
            section("scenario/scenario_constants.h", "enum\n{\n\tMAXIMUM_TRIGGER_VOLUMES_PER_SCENARIO", "\n};"),
            section("tag_files/tag_groups.h", "struct tag_block\n", "\n};"),
            section("scenario/scenario.h", "struct scenario_object_name\n", "\n};"),
            section(placement, "enum\n{\n\tk_maximum_scenario_object_datum_count", "\n};"),
            section(placement, "static long const g_maximum_scenario_object_datum_counts", "\n};"),
            r"""
struct s_scenario_object { struct { long name_index; } header; };
struct scenario { tag_block object_names, placements[NUMBER_OF_OBJECT_TYPES]; };
static struct
{
	scenario map;
	scenario_object_name names[MAXIMUM_OBJECT_NAMES_PER_SCENARIO];
	s_scenario_object entries[128];
} data;
static scenario *global_scenario_get() { return &data.map; }
static struct s_cache_file_header { long total_tags_size, tag_data_size; } header = {sizeof(data), sizeof(data)};
static auto *cache_files_get_header() { return &header; }
static auto *cache_file_globals_get_tags_header() { return &data; }
""",
            f'#include "{(Path(__file__).resolve().parents[1] / "include/cache/cache_file_tag_blocks.h").as_posix()}"',
            r"""
static long g_object_name_list[MAXIMUM_OBJECT_NAMES_PER_SCENARIO];
static void object_type_get_placement_tag_block(long type, long *offset, long *stride)
{
	*offset = offsetof(scenario, placements) + type * sizeof(tag_block);
	*stride = sizeof(s_scenario_object);
}
struct object_type_definition { long placement_tag_block_offset, palette_tag_block_offset; };
static object_type_definition *object_type_definition_get(long type)
{
	static object_type_definition placed = {}, absent = {NONE, NONE};
	return g_maximum_scenario_object_datum_counts[type] ? &placed : &absent;
}
template<typename T, long N> struct c_static_array
{
	T values[N];
	T &operator[](long i) { assert(i >= 0 && i < N); return values[i]; }
};
template<long N> struct c_static_flags
{
	bool bits[N] = {};
	c_static_flags(long n, int) { assert(n == N); }
	void set(long i, bool b) { assert(i >= 0 && i < N); bits[i] = b; }
	bool test(long i) { assert(i >= 0 && i < N); return bits[i]; }
};
struct identifier { long type; bool is_scenario_object() { return true; } long get_type() { return type; } };
static struct object_datum
{
	struct { identifier object_identifier; long scenario_datum_index; short name_index; } object;
} live;
static object_datum *object_get(long) { return &live; }
template<typename T> struct c_object_iterator
{
	bool done;
	void begin(int, int) { done = false; }
	bool next() { if (done) return false; done = true; return true; }
	T *get_datum() { return &live; }
};
static long created;
static void objects_memory_compact() {}
static void objects_garbage_collection() {}
static tag_block *scenario_get_object_type_scenario_palette(scenario *, long) { return nullptr; }
static void *tag_block_get_element_with_size(tag_block *b, long i, long size) { return (byte *)b->address + i * size; }
static bool scenario_object_has_persistent_state(s_scenario_object *) { return false; }
static bool scenario_object_can_be_placed_in_active_bsp(long, s_scenario_object *, int) { return true; }
static void object_new_from_scenario(long, long, s_scenario_object *, tag_block *, bool) { ++created; }
""",
            section(placement, "tag_block *scenario_get_object_type_scenario_datums("),
            section(placement, "void object_placement_create_bsp_objects("),
            section(objects, "static bool object_name_index_valid("),
            section(objects, "static bool object_name_placement_valid("),
            section(objects, "void object_set_object_index_for_name_index("),
            section(objects, "static void object_name_list_delete(long object_index)\n{"),
            r"""
int main()
{
	tag_block &block = data.map.placements[0];
	block = {128, data.entries};
	for (auto &entry : data.entries)
		entry.header.name_index = NONE;
	auto reject = []()
	{
		try { object_placement_create_bsp_objects(); assert(false); }
		catch (std::runtime_error const &) {}
		assert(!created);
	};
	live.object.scenario_datum_index = 128;
	reject();
	live.object.scenario_datum_index = 127;
	live.object.object_identifier.type = NUMBER_OF_OBJECT_TYPES;
	reject();
	live.object.object_identifier.type = 0;
	block.count++;
	reject();
	block.count--;
	block.address = data.entries + 1;
	reject();
	block.address = data.entries;
	object_placement_create_bsp_objects();
	assert(created == 127);

	short slot = MAXIMUM_OBJECT_NAMES_PER_SCENARIO - 1;
	data.map.object_names = {slot, data.names};
	object_set_object_index_for_name_index(slot, 8);
	assert(!g_object_name_list[slot]);
	data.map.object_names.count++;
	auto &name = data.names[slot];
	name.runtime_scenario_datum_index = NONE;
	assert(!object_name_placement_valid(&name, slot));
	name.runtime_scenario_datum_index = 128;
	assert(!object_name_placement_valid(&name, slot));
	name.runtime_scenario_datum_index--;
	assert(!object_name_placement_valid(&name, slot));
	data.entries[127].header.name_index = slot;
	name.runtime_object_type = NONE;
	assert(!object_name_placement_valid(&name, slot));
	name.runtime_object_type = NUMBER_OF_OBJECT_TYPES;
	assert(!object_name_placement_valid(&name, slot));
	name.runtime_object_type = _object_type_biped;
	assert(object_name_placement_valid(&name, slot));
	object_set_object_index_for_name_index(slot, 7);
	assert(g_object_name_list[slot] == 7);
	data.map.object_names.count++;
	object_set_object_index_for_name_index(slot, 8);
	assert(g_object_name_list[slot] == 7);
	live.object.name_index = slot;
	object_name_list_delete(7);
	assert(g_object_name_list[slot] == NONE);
}
""",
        )))
