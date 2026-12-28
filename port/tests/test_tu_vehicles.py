"""Check native TU scenario definitions before tag fixup."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


def scenario_source():
    header = "physics/havok_vehicle_physics_definitions.h"
    physics = "physics/havok_vehicle_physics_definitions.cpp"
    scenario = "scenario/scenario.cpp"
    animation = "animations/animation_definitions.cpp"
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
        section("tag_files/tag_group_tags.h", "#define MODEL_ANIMATION_GRAPH_TAG ", "\n"),
        section("models/render_model_definitions.h", "enum\n{\n\tMAXIMUM_NODES_PER_MODEL", "\n};"),
        "typedef unsigned char byte; typedef long string_id; struct real_vector3d { real v[3]; };",
        section("animations/animation_definitions.h", "struct animation_graph_node\n", "\n};"),
        r"""
struct c_model_animation_graph
{
	struct { tag_block node_list; } resources;
	animation_graph_node *get_node(long index) const;
};
""",
        section(animation, "animation_graph_node *c_model_animation_graph::get_node("),
        section(animation, "bool animation_graph_nodes_valid("),
        section("tag_files/tag_group_tags.h", "#define WEAPON_DEFINITION_TAG ", "\n"),
        section("tag_files/tag_group_tags.h", "#define RENDER_MODEL_DEFINITION_TAG ", "\n"),
        section("tag_files/tag_group_tags.h", "#define GAME_GLOBALS_DEFINITION_TAG ", "\n"),
        section("tag_files/tag_groups.h", "struct tag_reference\n", "\n};"),
        section("items/weapon_definitions.h", "struct weapon_first_person_interface_definition\n", "\n};"),
        section("game/game_globals.h", "struct s_game_globals_player_representation\n", "\n};"),
        section("interface/first_person_weapons.h", "enum\n{\n\tMAXIMUM_NUMBER_OF_FIRST_PERSON_MODELS", "\n};"),
        r"""
struct render_model_node { long value; };
struct render_model_definition { tag_block nodes; };
struct weapon_definition { struct { struct { tag_block first_person; } interface_definition; } weapon; };
struct s_game_globals { tag_block player_representation; };
struct cache_file_tags_header { long tag_count; cache_file_tag_instance *tag_instances; };
struct s_cache_file_header { long total_tags_size, tag_data_size; };
static cache_file_tags_header *tags;
static s_cache_file_header header;
static cache_file_tags_header const *cache_file_globals_get_tags_header() { return tags; }
static s_cache_file_header const *cache_files_get_header() { return &header; }
""",
        f'#include "{(Path(__file__).resolve().parents[1] / "include/cache/cache_file_tag_blocks.h").as_posix()}"',
        section("interface/first_person_weapons.cpp", "static bool first_person_weapon_model_valid("),
        section("interface/first_person_weapons.cpp", "bool first_person_weapon_nodes_valid("),
        section(scenario, "static bool scenario_definitions_valid("),
        section(scenario, "bool scenario_load("),
    ))


class TUScenarioDefinitions(unittest.TestCase):
    def test_animation_nodes(self):
        run_probe(scenario_source() + r"""
int main()
{
	struct
	{
		c_model_animation_graph graph;
		animation_graph_node nodes[MAXIMUM_NODES_PER_MODEL];
	} tag = {};
	loaded = true;
	global_tag_instances[1] = {MODEL_ANIMATION_GRAPH_TAG, 1, &tag.graph, sizeof(tag)};
	assert(scenario_load("test") && fixups == 1);
	tag.graph.resources.node_list = {MAXIMUM_NODES_PER_MODEL, tag.nodes};
	for (short index = 0; index < MAXIMUM_NODES_PER_MODEL; index++)
	{
		tag.nodes[index].parent_node_index = index ? 0 : NONE;
		tag.nodes[index].first_child_node_index = index ? NONE : 1;
		tag.nodes[index].next_sibling_node_index = index && index + 1 < MAXIMUM_NODES_PER_MODEL ? index + 1 : NONE;
	}
	assert(scenario_load("test") && fixups == 2);
	tag.nodes[1].parent_node_index = NONE;
	assert(!scenario_load("test") && unloads == 1 && errors == 1 && fixups == 2);
	tag.nodes[1].parent_node_index = 0;
	global_tag_instances[1].size--;
	assert(!scenario_load("test") && unloads == 2 && errors == 2 && fixups == 2);
	global_tag_instances[1].size++;
	tag.graph.resources.node_list.count++;
	assert(!scenario_load("test") && unloads == 3 && fixups == 2);
	tag.graph.resources.node_list.count--;
	tag.nodes[1].next_sibling_node_index = 1;
	assert(!scenario_load("test") && unloads == 4 && fixups == 2);
	tag.nodes[1].next_sibling_node_index = 2;
	assert(scenario_load("test") && fixups == 3);
}
""")

    def test_first_person_nodes(self):
        run_probe(scenario_source() + r"""
int main()
{
	struct
	{
		cache_file_tags_header tags;
		render_model_node nodes[MAXIMUM_NODES_PER_FIRST_PERSON_MODEL];
		weapon_first_person_interface_definition entry;
		s_game_globals_player_representation player;
		weapon_definition weapon;
		s_game_globals globals;
		render_model_definition model;
		c_model_animation_graph graph;
	} map = {};
	cache_file_tag_instance references[] = {
		{RENDER_MODEL_DEFINITION_TAG, 0, &map.model, sizeof(map.model)},
		{MODEL_ANIMATION_GRAPH_TAG, 1, &map.graph, sizeof(map.graph)}
	};
	tags = &map.tags;
	map.tags = {2, references};
	header = {sizeof(map), sizeof(map) - sizeof(map.tags)};
	map.weapon.weapon.interface_definition.first_person = {1, &map.entry};
	map.entry.animations.index = 1;
	map.model.nodes = {MAXIMUM_NODES_PER_FIRST_PERSON_MODEL, map.nodes};
	map.graph.resources.node_list.count = MAXIMUM_NODES_PER_FIRST_PERSON_MODEL;
	loaded = true;
	global_tag_instances[1] = {WEAPON_DEFINITION_TAG, 1, &map.weapon, sizeof(map.weapon)};
	assert(scenario_load("test") && fixups == 1);
	map.graph.resources.node_list.count++;
	assert(!scenario_load("test") && unloads == 1 && fixups == 1);
	map.graph.resources.node_list.count--;
	map.model.nodes.count++;
	assert(!scenario_load("test") && unloads == 2 && fixups == 1);
	global_tag_instances[1] = {GAME_GLOBALS_DEFINITION_TAG, 1, &map.globals, sizeof(map.globals)};
	map.globals.player_representation = {1, &map.player};
	assert(!scenario_load("test") && unloads == 3 && fixups == 1);
	map.model.nodes.count--;
	assert(scenario_load("test") && fixups == 2);
	header.tag_data_size--;
	assert(!scenario_load("test") && unloads == 4 && fixups == 2);
	header.tag_data_size++;
	references[0].tag_index = 0x10000;
	assert(!scenario_load("test") && unloads == 5 && fixups == 2);
	references[0].tag_index = 0;
	map.player.first_person_hands.index = 1;
	assert(!scenario_load("test") && unloads == 6 && fixups == 2);
	map.player.first_person_hands.index = NONE;
	assert(scenario_load("test") && fixups == 3);
}
""")

    def test_vehicle_admission(self):
        run_probe(scenario_source() + r"""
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
