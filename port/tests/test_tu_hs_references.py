"""Exercise TU script object and flag lookups with isolated handles and map data."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


class TUScriptReferences(unittest.TestCase):
    def test_references(self):
        script = "hs/hs_library_external.cpp"
        source = "\n".join((
            r"""
#include <assert.h>
#include <stddef.h>
#define OPENH2_NATIVE
#define NONE (-1)
#define PIN(value, low, high) ((value) > (high) ? (high) : (value) < (low) ? (low) : (value))
typedef float real;
struct real_point3d { real x, y, z; };
struct real_euler_angles2d { real yaw, pitch; };
""",
            section("cseries/cseries.h", "#define VALID_INDEX(", "\n"),
            section("tag_files/tag_groups.h", "struct tag_block\n", "\n};"),
            section("tag_files/tag_groups.h", "#ifdef DEBUG\n#define TAG_BLOCK_GET_ELEMENT", "\n#endif"),
            section("scenario/scenario.h", "struct scenario_cutscene_flag\n", "\n};"),
            r"""
struct scenario { tag_block cutscene_flags; };
static scenario map;
static scenario_cutscene_flag flag;
static scenario *global_scenario_get() { return &map; }
struct s_cache_file_header { long total_tags_size, tag_data_size; };
static s_cache_file_header header = {sizeof(flag), sizeof(flag)};
static auto *cache_files_get_header() { return &header; }
static void *cache_file_globals_get_tags_header() { return &flag; }
#include "cache/cache_file_tag_blocks.h"
struct object_datum
{
	struct { real_point3d bounding_sphere_center; real shield_vitality, maximum_shield_vitality; } object;
};
static object_datum target;
static object_datum *object_try_and_get(long i) { return i == 1 || i == 2 ? &target : nullptr; }
static object_datum *unit_try_and_get(long i) { return i == 1 ? &target : nullptr; }
static object_datum *object_get(long i) { assert(object_try_and_get(i)); return &target; }
static void unit_get_head_position(long i, real_point3d *p) { assert(i == 1); p->x = 1; }
static real const k_degrees_to_radians = 1;
static real seen;
static bool unit_can_see_point(long i, real_point3d const *p, real)
{
	assert(i == 1);
	seen = p->x;
	return true;
}
""",
            section(script, "bool hs_unit_can_see_object("),
            section(script, "static bool hs_cutscene_flag_valid("),
            section(script, "bool hs_unit_can_see_flag("),
            section(script, "void hs_object_set_shield("),
            r"""
int main()
{
	target.object.maximum_shield_vitality = 8;
	target.object.bounding_sphere_center.x = 2;
	hs_object_set_shield(2, 0.5f);
	hs_object_set_shield(3, 1);
	assert(target.object.shield_vitality == 4);
	assert(!hs_unit_can_see_object(1, 3, 0) && !hs_unit_can_see_object(3, 1, 0));
	assert(hs_unit_can_see_object(1, 1, 0) && seen == 1);
	assert(hs_unit_can_see_object(1, 2, 0) && seen == 2);
	map.cutscene_flags = {1, &flag};
	flag.position.x = 3;
	assert(!hs_unit_can_see_flag(1, NONE, 0) && !hs_unit_can_see_flag(1, 1, 0));
	header.tag_data_size--;
	assert(!hs_unit_can_see_flag(1, 0, 0) && seen == 2);
	header.tag_data_size++;
	assert(!hs_unit_can_see_flag(3, 0, 0));
	assert(hs_unit_can_see_flag(1, 0, 0) && seen == 3);
}
""",
        ))
        run_probe(source, includes=[Path(__file__).resolve().parents[1] / "include"])
