"""Exercise the TU flight evaluation cache with isolated area and pathfinding data."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


class TUFlightHints(unittest.TestCase):
    def test_flight_hint_cache(self):
        flight = "ai/path_flying.cpp"
        firing = "ai/firing_positions.h"
        source = "\n".join((
            r"""
#include <assert.h>
#include <stdexcept>
#define OPENH2_NATIVE
#define match_assert(file, line, expression) assert(expression)
#define TEST_FLAG(x, bit) ((x) & (1 << (bit)))
#define error(...) ((void)0)
typedef unsigned char byte;
""",
            section("cseries/cseries.h", "#define SHORT_MAX ", "\n"),
            section("cseries/cseries.h", "#define VALID_INDEX(", "\n"),
            section("tag_files/tag_groups.h", "struct tag_block\n", "\n};"),
            section("tag_files/tag_groups.h", "#ifdef DEBUG\n#define TAG_BLOCK_GET_ELEMENT", "\n#endif"),
            section(flight, "enum\n{\n\tk_max_flight_hints_per_area", "/* ---------- prototypes */"),
            section(firing, "enum\n{\n\tMAXIMUM_FIRING_POSITIONS_PER_ZONE", "\n};"),
            section(firing, "struct flight_hint_evaluation\n", "\n};"),
            section(firing, "struct flight_evaluation_cache\n", "\n};"),
            section("ai/ai_hint_definitions.h", "struct user_flight_hint\n", "\n};"),
            r"""
template<int size> struct c_static_flags
{
	bool bits[size];
	void clear() { for (bool &v : bits) v = false; }
	bool test(int i) { assert(VALID_INDEX(i, size)); return bits[i]; }
	void set(int i, bool value) { assert(VALID_INDEX(i, size)); bits[i] = value; }
};
struct scenario { tag_block ai_zones; };
struct zone_definition { tag_block areas; };
struct area_definition { tag_block flight_hint_references; };
struct pathfinding_data { tag_block user_hints; };
struct user_hint_data { tag_block flight_hints; };
static scenario map;
static pathfinding_data data;
static scenario *global_scenario_get() { return &map; }
static pathfinding_data *global_pathfinding_data_get() { return &data; }
static flight_hint_reference refs[2];
struct s_cache_file_header { long total_tags_size, tag_data_size; };
static s_cache_file_header header = {sizeof(refs), sizeof(refs)};
static auto *cache_files_get_header() { return &header; }
static auto *cache_file_globals_get_tags_header() { return refs; }
#include "cache/cache_file_tag_blocks.h"
""",
            section(flight, "static void flight_hint_references_check("),
            section(flight, "static void flight_hint_check_points("),
            section(flight, "void flight_evaluation_cache_new("),
            section(flight, "void flight_evaluation_cache_add_area("),
            r"""
int main()
{
	short const last = k_max_flight_hints_per_area - 1;
	short const point = k_max_points_per_flight_hint - 1;
	user_flight_hint hints[k_max_flight_hints_per_area] = {};
	byte points[k_max_points_per_flight_hint] = {};
	hints[last].points = {k_max_points_per_flight_hint, points};
	user_hint_data user = {{k_max_flight_hints_per_area, hints}};
	data.user_hints = {1, &user};
	refs[0] = {last, 0};
	refs[1] = {last, point};
	area_definition area = {{2, refs}};
	zone_definition zone = {{1, &area}};
	map.ai_zones = {1, &zone};
	flight_evaluation_cache cache;
	auto load = [&]() {
		flight_evaluation_cache_new(&cache);
		try { flight_evaluation_cache_add_area(&cache, 0, 0); }
		catch (std::runtime_error const &) { return false; }
		return true;
	};
	assert(load() && cache.point_count == k_max_points_per_flight_hint);
	assert(cache.evaluations[point].flight_hint_index == last);
	assert(cache.evaluations[point].point_index == point);
	refs[1].point_index++;
	assert(!load() && !cache.point_count);
	refs[1].point_index--;
	refs[1].flight_hint_index = -1;
	assert(!load() && !cache.point_count);
	refs[1].flight_hint_index = last + 1;
	assert(!load() && !cache.point_count);
	refs[1].flight_hint_index = last;
	hints[last].points.count++;
	assert(!load() && !cache.point_count);
	hints[last].points.count--;
	assert(load() && cache.point_count == k_max_points_per_flight_hint);
}
""",
        ))
        run_probe(source, includes=[Path(__file__).resolve().parents[1] / "include"])
