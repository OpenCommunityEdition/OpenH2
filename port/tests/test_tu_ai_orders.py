"""Exercise TU order triggers and firing position ranges with isolated scenario data."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


class TUAIOrders(unittest.TestCase):
    def test_triggers_and_areas(self):
        orders = "ai/ai_orders.cpp"
        header = "ai/ai_orders.h"
        position = "ai/actor_firing_position.cpp"
        firing = "ai/firing_positions.h"
        source = "\n".join((
            r"""
#include <assert.h>
#include <stdexcept>
#define OPENH2_NATIVE
#define NONE (-1)
#define TEST_BIT(value, bit) (((value) & (1UL << (bit))) != 0)
#define error(...) assert(false)
typedef unsigned char byte;
typedef unsigned long dword;
typedef float real;
""",
            section("cseries/cseries.h", "#define SHORT_MAX ", "\n"),
            section("cseries/cseries.h", "#define VALID_INDEX(", "\n"),
            section("memory/data.h", "#define DATUM_INDEX_TO_ABSOLUTE_INDEX(", "\n"),
            section("tag_files/tag_groups.h", "struct tag_block\n", "\n};"),
            section("tag_files/tag_groups.h", "#ifdef DEBUG\n#define TAG_BLOCK_GET_ELEMENT", "\n#endif"),
            section(orders, "enum\n{\n\tk_maximum_triggers", "\n};"),
            section(orders, "struct order_completion_condition_definition\n", "\n};"),
            section(header, "enum\n{\n\t_trigger_combination_rule_or", "\n};"),
            section(header, "enum\n{\n\t_trigger_latch_bit", "\n};"),
            section(header, "struct trigger_definition\n", "\n};"),
            section(firing, "enum\n{\n\tMAXIMUM_FIRING_POSITIONS_PER_ZONE", "\n};"),
            section(firing, "struct firing_position_ref\n", "\n};"),
            section(firing, "#define FIRING_POSITION_REF_DYNAMIC(", "\n"),
            section("ai/zone.h", "struct zone_definition\n", "\n};"),
            r"""
struct area_definition { short starting_index, count; };
struct firing_position_definition { short area_index; };
struct scenario { tag_block ai_triggers, ai_zones; };
static struct
{
	scenario definition;
	trigger_definition triggers[k_maximum_triggers];
	order_completion_condition_definition condition;
	zone_definition zones[SHORT_MAX + 1];
	area_definition area;
	firing_position_definition points[MAXIMUM_FIRING_POSITIONS_PER_ZONE];
} map;
static auto *global_scenario_get() { return &map.definition; }
struct s_cache_file_header { long total_tags_size, tag_data_size; };
static s_cache_file_header header = {sizeof(map), sizeof(map) - sizeof(map.definition)};
static auto *cache_files_get_header() { return &header; }
static void *cache_file_globals_get_tags_header() { return &map; }
#include "cache/cache_file_tag_blocks.h"
static struct flags
{
	bool active;
	bool test(long index) { assert(index == k_maximum_triggers - 1); return active; }
	void set(long index, bool value) { assert(index == k_maximum_triggers - 1); active = value; }
} activations;
static flags *g_trigger_activations = &activations;
static long calls;
static bool squad_condition_satisfied(order_completion_condition_definition *, long, bool *)
{
	calls++;
	return true;
}
static bool group_condition_satisfied(order_completion_condition_definition *, long, bool *) { return false; }
""",
            section(orders, "static void trigger_definitions_check("),
            section(orders, "static trigger_definition *trigger_definition_get("),
            section(orders, "bool trigger_test("),
            section("ai/zone.cpp", "zone_definition *zone_definition_get("),
            section(position, "static void area_check_firing_positions("),
            section(position, "bool area_valid_firing_positions(short zone_index, short area_index, firing_position_ref firing_position_index)\n{"),
            r"""
template<typename F> void rejected(F call)
{
	try { call(); assert(false); } catch (std::runtime_error const &) {}
}

int main()
{
	short last = k_maximum_triggers - 1;
	map.definition.ai_triggers = {k_maximum_triggers, map.triggers};
	map.triggers[last].flags = 1UL << _trigger_latch_bit;
	map.triggers[last].conditions = {1, &map.condition};
	auto test = [](short index) { return trigger_test(index, NONE, NONE); };
	rejected([&] { test(NONE); });
	rejected([&] { test(last + 1); });
	map.definition.ai_triggers.count++;
	rejected([&] { test(last); });
	map.definition.ai_triggers.count--;
	map.triggers[last].conditions.address = nullptr;
	rejected([&] { test(last); });
	assert(!calls && !activations.active);
	map.triggers[last].conditions.address = &map.condition;
	assert(test(last) && test(last) && calls == 1 && activations.active);

	map.definition.ai_zones = {SHORT_MAX + 1, map.zones};
	rejected([] { zone_definition_get(0); });
	map.definition.ai_zones.count--;
	assert(zone_definition_get((1 << 16) | (SHORT_MAX - 1)) == &map.zones[SHORT_MAX - 1]);
	map.definition.ai_zones.count = 1;
	map.zones[0].areas = {1, &map.area};
	map.zones[0].firing_points = {MAXIMUM_FIRING_POSITIONS_PER_ZONE, map.points};
	firing_position_ref ref = {MAXIMUM_FIRING_POSITIONS_PER_ZONE - 1, 0};
	auto in_area = [&]() { return area_valid_firing_positions(0, 0, ref); };
	map.area = {NONE, 0};
	assert(!in_area());
	map.area.count++;
	rejected(in_area);
	map.area = {ref.firing_position_index, 2};
	rejected(in_area);
	map.area.count--;
	rejected([&] { area_valid_firing_positions(0, 1, ref); });
	rejected([] { zone_definition_get(1); });
	assert(in_area());
}
""",
        ))
        run_probe(source, includes=[Path(__file__).resolve().parents[1] / "include"])
