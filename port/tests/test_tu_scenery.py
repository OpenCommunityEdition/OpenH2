"""Check TU scenery placement and slot changes with an isolated active map."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


class TUScenery(unittest.TestCase):
    def test_scenery(self):
        unit = "physics/havok_shapes.cpp"
        source = "\n".join((
            r"""
#include <assert.h>
#include <stdexcept>
#include <string.h>
#define OPENH2_NATIVE
#define NONE (-1)
#define NUMBEROF(a) (sizeof(a) / sizeof((a)[0]))
#define match_assert(file, line, condition) assert(condition)
#define IN_RANGE(x, a, b) ((x) >= (a) && (x) <= (b))
#define TEST_BIT(x, bit) ((x) & (1UL << (bit)))
#define csmemset memset
enum { _object_header_being_deleted_bit = 0, _object_type_scenery = 0, _object_mask_scenery = 1 };
""",
            section("cseries/cseries.h", "#define VALID_INDEX(", "\n"),
            section("tag_files/tag_groups.h", "struct tag_block\n", "\n};"),
            section("tag_files/tag_groups.h", "#ifdef DEBUG\n#define TAG_BLOCK_GET_ELEMENT", "\n#endif"),
            section(unit, "enum\n{\n\tMAXIMUM_SCENERY_DATUMS_PER_SCENARIO", "\n};"),
            section(unit, "struct s_havok_shape_globals\n", "\n};"),
            r"""
static s_havok_shape_globals globals;
static auto *g_havok_shape_globals = &globals;
struct s_scenario_object {};
struct s_scenario_scenery { struct { short havok_mopp_index; } scenery; };
struct scenery_datum { struct { long scenario_datum_index; } object; };
static scenery_datum placement;
static scenery_datum *scenery_get(long) { return &placement; }
static bool scenario_object_can_be_placed_in_active_bsp(long, s_scenario_object const *, long) { return true; }
struct object_header_datum { long cluster_index, type, flags; };
static object_header_datum object_header_data;
template<typename T> struct c_data_iterator
{
	bool more;
	void begin(T) { more = true; }
	bool next() { bool result = more; more = false; return result; }
	long get_index() { return 3; }
	T *get_datum() { return &object_header_data; }
};
static s_scenario_scenery items[MAXIMUM_SCENERY_DATUMS_PER_SCENARIO];
struct scenario { tag_block scenery; };
static scenario map = {{NUMBEROF(items),items}};
static scenario *global_scenario_get() { return &map; }
struct s_cache_file_header { long total_tags_size, tag_data_size; };
static s_cache_file_header header = {sizeof(items),sizeof(items)};
static auto *cache_files_get_header() { return &header; }
static auto *cache_file_globals_get_tags_header() { return items; }
#include "cache/cache_file_tag_blocks.h"
struct c_environment_surface_shape
{
	static long get_object_array_index(long);
	static void set_object_array_index(long, long);
	static void notify_mopp_object_deleted(long, long);
};
""",
            section(unit, "long c_environment_surface_shape::get_object_array_index("),
            section(unit, "inline void c_environment_surface_shape::set_object_array_index("),
            section(unit, "void c_environment_surface_shape::notify_mopp_object_deleted("),
            section(unit, "void havok_shapes_initialize_mopp_object_index_array()"),
            section("objects/scenery.cpp", "long scenery_get_mopp_index("),
            r"""
template<typename F> static bool rejected(F work)
{
	try { work(); }
	catch (std::runtime_error const &) { return true; }
	return false;
}
int main()
{
	using shape = c_environment_surface_shape;
	constexpr long count = MAXIMUM_SCENERY_DATUMS_PER_SCENARIO;
	placement.object.scenario_datum_index = count - 1;
	auto &slot = items[count - 1].scenery.havok_mopp_index;
	havok_shapes_initialize_mopp_object_index_array();
	assert(scenery_get_mopp_index(3) == NONE && shape::get_object_array_index(0) == NONE);
	slot = count;
	havok_shapes_initialize_mopp_object_index_array();
	assert(scenery_get_mopp_index(3) == count - 1 && shape::get_object_array_index(count - 1) == 3);
	placement.object.scenario_datum_index++;
	assert(rejected(havok_shapes_initialize_mopp_object_index_array));
	assert(shape::get_object_array_index(count - 1) == 3);
	placement.object.scenario_datum_index--;
	slot++;
	assert(rejected(havok_shapes_initialize_mopp_object_index_array));
	assert(shape::get_object_array_index(count - 1) == 3);
	slot = -1;
	assert(rejected([] { scenery_get_mopp_index(3); }));
	assert(rejected([] { shape::set_object_array_index(count, 0); }));
	assert(rejected([] { shape::get_object_array_index(-1); }));
	shape::notify_mopp_object_deleted(3, count - 1);
	assert(shape::get_object_array_index(count - 1) == NONE);
	slot = 1;
	havok_shapes_initialize_mopp_object_index_array();
	assert(shape::get_object_array_index(0) == 3);
}
""",
        ))
        run_probe(source, includes=[Path(__file__).resolve().parents[1] / "include"])
