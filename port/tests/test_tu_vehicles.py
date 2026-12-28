"""Check native TU scenario admission before vehicle fixup, without a physics world."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


def vehicle_source():
    header = "physics/havok_vehicle_physics_definitions.h"
    physics = "physics/havok_vehicle_physics_definitions.cpp"
    scenario = "scenario/scenario.cpp"
    return "\n".join((
        r"""
#include <assert.h>
#define NONE (-1)
#define OPENH2_NATIVE
typedef float real;
""",
        section("memory/data.h", "#define DATUM_INDEX_TO_ABSOLUTE_INDEX(", "\n"),
        section("tag_files/tag_group_tags.h", "#define VEHICLE_DEFINITION_TAG ", "\n"),
        section("tag_files/tag_groups.h", "struct tag_block\n", "\n};"),
        section("tag_files/tag_groups.h", "#ifdef DEBUG\n#define TAG_BLOCK_GET_ELEMENT", "\n#endif"),
        section("cache/cache_files.h", "struct cache_file_tag_instance\n", "\n};"),
        section(header, "enum\n{\n\tk_maximum_anti_gravity_points_", "\n};"),
        section(header, "struct s_havok_vehicle_physics_definition\n", "\n};"),
        section(physics, "enum\n{\n\tk_maximum_multisphere_shapes_", "\n};"),
        r"""
/* Only the counted elements and the admission decision are exercised here. */
struct s_anti_gravity_point_definition { long value; };
struct s_friction_point_definition { long value; };
struct s_vehicle_phantom_shape_definition { long multisphere_count; };
struct vehicle_definition { struct { s_havok_vehicle_physics_definition physics; } vehicle; };
struct tag_iterator { struct { long absolute_index; } iterator; };
static cache_file_tag_instance global_tag_instances[2];
static void tag_iterator_new(tag_iterator *it, long) { it->iterator.absolute_index = 0; }
static long tag_iterator_next(tag_iterator *it)
{
	long &index = it->iterator.absolute_index;
	return index < 2 ? global_tag_instances[index++].tag_index : NONE;
}
static long fixups, unloads, errors, missing;
static bool loaded;
enum { _error_log };
static void error(int, char const *, ...) { ++errors; }
static bool scenario_tags_load(char const *) { return loaded; }
static void scenario_tags_fixup() { ++fixups; }
static void scenario_unload() { ++unloads; }
static void tag_load_missing_tags_report() { ++missing; }
""",
        section(physics, "bool havok_vehicle_physics_definition_valid("),
        section(scenario, "static bool scenario_vehicle_definitions_valid("),
        section(scenario, "bool scenario_load("),
    ))


class TUVehicles(unittest.TestCase):
    def test_vehicle_admission(self):
        run_probe(vehicle_source() + r"""
int main()
{
	struct
	{
		vehicle_definition definition;
		s_anti_gravity_point_definition lift[k_maximum_anti_gravity_points_per_vehicle_physics_definition];
		s_friction_point_definition friction[k_maximum_friction_points_per_vehicle_physics_definition];
		s_vehicle_phantom_shape_definition phantom;
	} tag = {};
	assert(!scenario_load("test") && !fixups && !unloads && missing == 1 && errors == 1);
	loaded = true;
	global_tag_instances[1] = {VEHICLE_DEFINITION_TAG, 1, &tag.definition, sizeof(tag)};
	assert(scenario_load("test") && fixups == 1);

	auto &physics = tag.definition.vehicle.physics;
	physics.anti_gravity_points = {k_maximum_anti_gravity_points_per_vehicle_physics_definition, tag.lift};
	physics.friction_points = {k_maximum_friction_points_per_vehicle_physics_definition, tag.friction};
	physics.phantom_shapes = {1, &tag.phantom};
	tag.phantom.multisphere_count = k_maximum_multisphere_shapes_per_phantom_shape;
	assert(scenario_load("test") && fixups == 2);
	global_tag_instances[1].size--;
	assert(!scenario_load("test") && fixups == 2 && unloads == 1 && errors == 2 && missing == 1);
	global_tag_instances[1].size++;
	assert(scenario_load("test") && fixups == 3);
}
""")
