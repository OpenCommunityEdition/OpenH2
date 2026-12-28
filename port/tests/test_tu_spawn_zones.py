"""Check the TU spawn zone builder against an isolated scenario."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


class TUSpawnZones(unittest.TestCase):
    def test_spawn_zones(self):
        types = "game/multiplayer_definitions.h"
        scenario = "scenario/scenario_definitions.h"
        source = "\n".join((
            r"""
#include <assert.h>
#include <stdexcept>
#define OPENH2_NATIVE
typedef float real;
typedef long string_id;
typedef unsigned char byte;
template<typename T, long N> struct c_static_array
{
	T entries[N];
	T &operator[](long index) { assert(index >= 0 && index < N); return entries[index]; }
};
""",
            section("tag_files/tag_groups.h", "struct tag_block\n", "\n};"),
            section("tag_files/tag_groups.h", "#ifdef DEBUG\n#define TAG_BLOCK_GET_ELEMENT", "\n#endif"),
            section(types, "enum e_dynamic_respawn_zone_type\n", "\n};"),
            section(types, "struct s_dynamic_spawn_zone_definition\n", "\n};"),
            section(types, "struct s_multiplayer_globals_definition\n", "\n};"),
            section(scenario, "struct s_dynamic_spawn_zone_overload\n", "\n};"),
            section(scenario, "struct s_scenario_spawn_data\n", "\n};"),
            section("game/game_engine_spawning.h", "struct s_spawn_zone\n", "string_id *dynamic_spawn_zone_names;\n};"),
            r"""
struct s_multiplayer_runtime_globals_definition
{
	real dynamic_spawn_lower_height, dynamic_spawn_upper_height;
	s_dynamic_spawn_zone_definition dynamic_spawn_zones[k_number_of_dynamic_spawn_zones];
};
struct scenario { tag_block spawn_data; };
struct s_game_globals { struct { long index; } multiplayer_globals; };
static struct
{
	s_game_globals globals;
	s_multiplayer_globals_definition multiplayer;
	s_multiplayer_runtime_globals_definition runtime;
	scenario level;
	s_scenario_spawn_data spawn;
	s_dynamic_spawn_zone_overload overrides[2];
} map;
static struct { long size; } global_tag_instances[1];
#define DATUM_INDEX_TO_ABSOLUTE_INDEX(i) (i)
static s_spawn_zone_globals spawn_zone_globals;
static string_id k_dynamic_spawn_zone_names[k_number_of_dynamic_spawn_zones];
static auto *scenario_get_game_globals() { return &map.globals; }
static auto *global_scenario_get() { return &map.level; }
#define tag_get(type, index) (&map.multiplayer)
struct s_cache_file_header { long total_tags_size, tag_data_size; };
static s_cache_file_header header = {sizeof(map), sizeof(map)};
static auto *cache_files_get_header() { return &header; }
static auto *cache_file_globals_get_tags_header() { return &map; }
#include "cache/cache_file_tag_blocks.h"
""",
            section("game/game_engine_spawning.cpp", "void game_engine_build_spawn_zone_globals("),
            r"""
int main()
{
	auto build = [] {
		try { game_engine_build_spawn_zone_globals(); }
		catch (std::runtime_error const &) { return false; }
		return true;
	};
	global_tag_instances[0].size = sizeof(map.multiplayer);
	assert(!build());
	map.multiplayer.runtime = {1, &map.runtime};
	global_tag_instances[0].size--;
	assert(!build());
	global_tag_instances[0].size++;
	map.runtime.dynamic_spawn_upper_height = 3;
	map.runtime.dynamic_spawn_zones[0].weight = 1;
	auto &zones = spawn_zone_globals.dynamic_spawn_zones;
	assert(build() && zones[0].weight == 1);
	map.level.spawn_data = {1, &map.spawn};
	map.spawn.dynamic_spawn_upper_height = 5;
	map.spawn.dynamic_spawn_overloads = {2, map.overrides};
	map.overrides[0].weight = 2;
	map.overrides[1].dynamic_zone_type = k_number_of_dynamic_spawn_zones;
	assert(!build() && zones[0].weight == 1 && spawn_zone_globals.upper_height == 3);
	map.overrides[1].dynamic_zone_type = -1;
	assert(!build());
	map.overrides[1].dynamic_zone_type = k_number_of_dynamic_spawn_zones - 1;
	map.overrides[1].weight = 4;
	assert(build() && zones[0].weight == 2 && spawn_zone_globals.upper_height == 5);
	assert(zones[k_number_of_dynamic_spawn_zones - 1].weight == 4);
	map.overrides[1].dynamic_zone_type = 0;
	assert(build() && zones[0].weight == 4);
	map.level.spawn_data = {};
	assert(build() && zones[0].weight == 1 && spawn_zone_globals.upper_height == 3);
}
""",
        ))
        run_probe(source, includes=[Path(__file__).resolve().parents[1] / "include"])
