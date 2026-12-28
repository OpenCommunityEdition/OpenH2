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
struct weapon_magazine_definition { long value; };
struct weapon_trigger_definition { short input, primary_barrel_index, secondary_barrel_index; };
struct weapon_barrel_definition { short magazine_index; };
struct _weapon_definition
{
	struct { tag_block first_person; } interface_definition;
	tag_block magazines, triggers, barrels;
};
struct weapon_definition { _weapon_definition weapon; };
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
        section("cseries/cseries.h", "#define VALID_INDEX(", "\n"),
        section("items/weapons.h", "enum\n{\n\tk_barrels_per_weapon_datum", "\n};"),
        section("items/weapon_definitions.h", "enum\n{\n\t_weapon_trigger_input_right_trigger", "\n};"),
        section("items/weapons.cpp", "bool weapon_definition_slots_valid("),
        section("tag_files/tag_group_tags.h", "#define SCENARIO_GROUP_TAG ", "\n"),
        section("ai/ai_mission_dialogue.h", "struct ai_scene\n", "\n};"),
        section("ai/ai_mission_dialogue.h", "struct ai_scene_role\n", "\n};"),
        section("ai/ai_mission_dialogue.cpp", "enum\n{\n\tk_maximum_ai_scenes", "\n};"),
        section("cseries/cseries.h", "#define SHORT_MAX ", "\n"),
        section("ai/squads.h", "struct squad_definition\n", "\n};"),
        section("ai/squads.h", "struct squad_group_definition\n", "\n};"),
        section("ai/squads.cpp", "#define k_maximum_squads", "\n\n"),
        r"""
struct actor_starting_location_definition { long value; };
struct scenario_structure_bsp_reference { long value; };
struct scenario { tag_block ai_squads, ai_squad_groups, ai_mission_dialogue_scenes, structure_bsp_references; };
""",
        section("ai/squads.cpp", "bool squad_definitions_valid("),
        section("ai/ai_mission_dialogue.cpp", "bool mission_dialogue_scenes_valid("),
        section("ai/ai_dialogue.h", "#define AI_DIALOGUE_DEFINITION_TAG ", "\n"),
        section("ai/ai_dialogue.h", "enum\n{\n\tk_max_vocalizations", "\n};"),
        section("ai/ai_dialogue.h", "struct vocalization\n", "\n};"),
        section("ai/ai_dialogue.h", "struct ai_dialogue_definitions\n", "\n};"),
        section("ai/ai_dialogue.cpp", "bool ai_dialogue_definitions_valid("),
        section("tag_files/tag_group_tags.h", "#define COLLISION_MODEL_DEFINITION_TAG ", "\n"),
        section("physics/collision_bsp_definitions.h", "enum\n{\n\tMAXIMUM_VERTICES_PER_COLLISION_SURFACE", "\n};"),
        "typedef unsigned short word; struct real_plane3d { real plane[4]; };",
        section("math/real_math.h", "union real_point3d\n", "\n};"),
        *(section("physics/collision_bsp_definitions.h", "struct " + name + "\n", "\n};")
          for name in ("bsp3d", "bsp2d", "collision_bsp", "collision_surface", "collision_edge", "collision_vertex")),
        section("physics/collision_model_definitions.h", "enum\n{\n\tk_maximum_collision_model_nodes", "\n\tcollision_bsp bsp;\n};"),
        section("physics/collision_model_definitions.cpp", "bool collision_model_definition_valid("),
        section("tag_files/tag_group_tags.h", "#define EFFECT_DEFINITION_TAG ", "\n"),
        section("effects/effect_definitions.h", "enum\n{\n\tMAXIMUM_EFFECT_LOCATIONS", "\n};"),
        r"""
struct effect_location_definition { long name; };
struct effect_part_definition { short location_index; };
struct effect_acceleration_definition { short location_index; };
struct c_beam_definition { short index; short get_location_index() const { return index; } };
struct c_particle_system_definition { long index; long get_location_index() const { return index; } };
struct effect_definition
{
	tag_block locations, events;
	tag_reference looping_sound;
	short looping_sound_location_index;
};
""",
        section("effects/effect_definitions.h", "struct effect_event_definition\n", "\n};"),
        section("effects/effects.cpp", "bool effect_locations_valid("),
        section(scenario, "static bool scenario_definitions_valid("),
        section(scenario, "bool scenario_load("),
    ))


class TUScenarioDefinitions(unittest.TestCase):
    def test_effect_locations(self):
        run_probe(scenario_source() + r"""
int main()
{
	struct
	{
		cache_file_tags_header table;
		effect_definition effect;
		effect_location_definition locations[MAXIMUM_EFFECT_LOCATIONS + 1];
		effect_event_definition event;
		c_beam_definition beam;
		c_particle_system_definition particle;
		effect_acceleration_definition acceleration;
		effect_part_definition part;
	} map = {};
	tags = &map.table;
	header = {sizeof(map), sizeof(map) - sizeof(map.table)};
	loaded = true;
	auto &effect = map.effect;
	global_tag_instances[1] = {EFFECT_DEFINITION_TAG, 1, &effect, sizeof(effect)};
	effect.looping_sound_location_index = NONE;
	assert(scenario_load("test"));
	effect.locations = {MAXIMUM_EFFECT_LOCATIONS + 1, map.locations};
	assert(!scenario_load("test"));
	effect.locations.count--;
	effect.events = {1, &map.event};
	map.event.beams = {1, &map.beam};
	map.event.particle_systems = {1, &map.particle};
	map.event.accelerations = {1, &map.acceleration};
	map.event.parts = {1, &map.part};
	map.acceleration.location_index = NONE;
	map.beam.index = MAXIMUM_EFFECT_LOCATIONS;
	assert(!scenario_load("test"));
	map.beam.index--;
	map.particle.index = MAXIMUM_EFFECT_LOCATIONS;
	assert(!scenario_load("test"));
	map.particle.index = map.beam.index;
	map.acceleration.location_index = MAXIMUM_EFFECT_LOCATIONS;
	assert(!scenario_load("test"));
	map.acceleration.location_index = NONE;
	effect.looping_sound_location_index = MAXIMUM_EFFECT_LOCATIONS;
	assert(!scenario_load("test") && fixups == 1 && unloads == 5);
	effect.looping_sound_location_index--;
	assert(scenario_load("test") && fixups == 2);
	map.particle.index = NONE;
	assert(scenario_load("test") && fixups == 3);
}
""")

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

    def test_weapon_slots(self):
        run_probe(scenario_source() + r"""
int main()
{
	struct
	{
		cache_file_tags_header tags;
		weapon_definition definition;
		weapon_magazine_definition magazines[k_magazines_per_weapon_datum + 1];
		weapon_trigger_definition triggers[k_triggers_per_weapon_datum + 1];
		weapon_barrel_definition barrels[k_barrels_per_weapon_datum + 1];
	} map = {};
	tags = &map.tags;
	header = {sizeof(map), sizeof(map) - sizeof(map.tags)};
	loaded = true;
	global_tag_instances[1] = {WEAPON_DEFINITION_TAG, 1, &map.definition, sizeof(map.definition)};
	auto &weapon = map.definition.weapon;
	weapon.triggers = {k_triggers_per_weapon_datum, map.triggers};
	weapon.magazines = {k_magazines_per_weapon_datum, map.magazines};
	weapon.barrels = {k_barrels_per_weapon_datum, map.barrels};
	map.triggers[1] = {k_weapon_trigger_input_count - 1, NONE, k_barrels_per_weapon_datum - 1};
	map.barrels[1].magazine_index = k_magazines_per_weapon_datum - 1;
	assert(scenario_load("test") && fixups == 1);
	auto reject = [&](auto &value) {
		value++;
		assert(!scenario_load("test") && fixups == 1);
		value--;
	};
	reject(weapon.magazines.count);
	reject(weapon.triggers.count);
	reject(weapon.barrels.count);
	reject(map.triggers[1].input);
	reject(map.triggers[1].secondary_barrel_index);
	reject(map.barrels[1].magazine_index);
	weapon.magazines = {};
	map.barrels[0].magazine_index = map.barrels[1].magazine_index = NONE;
	assert(scenario_load("test") && fixups == 2 && unloads == 6);
}
""")

    def test_collision_models(self):
        unit = "physics/collision_models.cpp"
        run_probe("\n".join((
            "#include <stdexcept>\n#include <string.h>",
            scenario_source(),
            section("models/model_definitions.h", "struct s_model_region\n", "\n\tbyte pad07;\n};"),
            section("physics/collision_models.h", "struct collision_model_bsp_iterator\n", "\n};"),
            r"""
#define match_assert(file, line, condition) assert(condition)
#define csmemset memset
#define csmemcpy memcpy
#define MIN(x, y) ((x) < (y) ? (x) : (y))
struct s_model_definition { tag_block runtime_regions; };
""",
            section(unit, "void collision_model_bsp_iterator_new("),
            section(unit, "bool collision_model_bsp_iterator_next("),
            r"""
int main()
{
	struct
	{
		cache_file_tags_header tags;
		collision_model_definition definition;
		collision_model_region regions[MAXIMUM_REGIONS_PER_MODEL];
		collision_model_permutation permutation;
		collision_model_bsp bsp;
		s_model_region region;
		s_model_permutation mapping;
		long physics[k_collision_bsp_physics_definition_size / sizeof(long)];
	} map = {};
	tags = &map.tags;
	header = {sizeof(map), sizeof(map) - sizeof(map.tags)};
	loaded = true;
	global_tag_instances[1] = {COLLISION_MODEL_DEFINITION_TAG, 1, &map.definition, sizeof(map.definition)};
	constexpr long last = MAXIMUM_REGIONS_PER_MODEL - 1;
	map.definition.regions = {MAXIMUM_REGIONS_PER_MODEL, map.regions};
	map.definition.nodes.count = 1;
	map.regions[last].permutations = {1,&map.permutation};
	map.permutation.bsps = {1,&map.bsp};
	map.bsp.bsp.bsp3d.nodes.count = 1;
	assert(scenario_load("test"));
	map.permutation.bsp_physics = {2,map.physics};
	assert(!scenario_load("test"));
	map.permutation.bsp_physics = {1,map.physics + 1};
	assert(!scenario_load("test"));
	map.permutation.bsp_physics.address = map.physics;
	map.definition.regions.count++;
	assert(!scenario_load("test"));
	map.definition.regions.count--;
	map.bsp.node_index = map.definition.nodes.count;
	assert(!scenario_load("test"));
	map.bsp.node_index = 0;
	assert(scenario_load("test") && unloads == 4 && fixups == 2);

	collision_model_bsp_iterator iterator;
	s_model_definition model = {{1,&map.region}};
	map.region.permutations = {1,&map.mapping};
	char indices[MAXIMUM_REGIONS_PER_MODEL] = {};
	auto begin = [&]() { collision_model_bsp_iterator_new(&iterator, &model, &map.definition, indices); };
	map.region.collision_region_index = NONE;
	begin();
	assert(!collision_model_bsp_iterator_next(&iterator));
	map.region.collision_region_index = MAXIMUM_REGIONS_PER_MODEL;
	bool rejected = false;
	try { begin(); }
	catch (std::runtime_error const &) { rejected = true; }
	assert(rejected);
	map.region.collision_region_index = last;
	begin();
	assert(collision_model_bsp_iterator_next(&iterator) && iterator.bsp == &map.bsp.bsp);
	assert(!collision_model_bsp_iterator_next(&iterator));
}
""",
        )))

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

    def test_squads_and_scenes(self):
        run_probe(scenario_source() + r"""
int main()
{
	struct
	{
		cache_file_tags_header tags;
		scenario definition;
		squad_definition squads[k_maximum_squads];
		squad_group_definition groups[k_maximum_squad_groups];
		actor_starting_location_definition starts[k_maximum_starting_locations];
		ai_scene scenes[k_maximum_ai_scenes];
		ai_scene_role roles[k_maximum_scene_roles];
	} map = {};
	loaded = true;
	tags = &map.tags;
	header = {sizeof(map), sizeof(map) - sizeof(map.tags)};
	global_tag_instances[1] = {SCENARIO_GROUP_TAG, 1, &map.definition, sizeof(map.definition)};
	assert(scenario_load("test") && fixups == 1);
	map.definition.ai_squads = {k_maximum_squads, map.squads};
	map.definition.ai_squad_groups = {k_maximum_squad_groups, map.groups};
	map.groups[0].parent_index = NONE;
	map.squads[0].parent_index = k_maximum_squad_groups - 1;
	map.squads[0].starting_locations = {k_maximum_starting_locations, map.starts};
	map.definition.ai_mission_dialogue_scenes = {k_maximum_ai_scenes, map.scenes};
	for (ai_scene &scene : map.scenes)
		scene.roles = {k_maximum_scene_roles, map.roles};
	assert(scenario_load("test") && fixups == 2);
	map.squads[0].starting_locations.count++;
	assert(!scenario_load("test") && unloads == 1);
	map.squads[0].starting_locations.count--;
	map.squads[0].parent_index++;
	assert(!scenario_load("test") && unloads == 2);
	map.squads[0].parent_index = NONE;
	map.groups[0].parent_index = k_maximum_squad_groups;
	assert(!scenario_load("test") && unloads == 3);
	map.groups[0].parent_index = NONE;
	map.definition.ai_squad_groups.count++;
	assert(!scenario_load("test") && unloads == 4);
	map.definition.ai_squad_groups.count--;
	map.definition.ai_squads.count++;
	assert(!scenario_load("test") && unloads == 5);
	map.definition.ai_squads.count--;
	map.definition.ai_mission_dialogue_scenes.count++;
	assert(!scenario_load("test") && unloads == 6);
	map.definition.ai_mission_dialogue_scenes.count--;
	map.scenes[0].roles.count = 0;
	assert(!scenario_load("test") && unloads == 7);
	map.scenes[0].roles.count = k_maximum_scene_roles + 1;
	assert(!scenario_load("test") && unloads == 8 && fixups == 2);
	map.scenes[0].roles.count = 1;
	map.definition.structure_bsp_references.count = 1;
	assert(!scenario_load("test") && unloads == 9 && fixups == 2);
	map.definition.structure_bsp_references.count = 0;
	assert(scenario_load("test") && fixups == 3);
}
""")

    def test_dialogue_vocalizations(self):
        run_probe(scenario_source() + r"""
int main()
{
	struct
	{
		cache_file_tags_header tags;
		ai_dialogue_definitions definition;
		vocalization lines[k_max_vocalizations];
	} map = {};
	loaded = true;
	tags = &map.tags;
	header = {sizeof(map), sizeof(map) - sizeof(map.tags)};
	global_tag_instances[1] = {AI_DIALOGUE_DEFINITION_TAG, 1, &map.definition, sizeof(map.definition)};
	map.definition.vocalizations = {k_max_vocalizations, map.lines};
	for (short index = 0; index < k_max_vocalizations; index++)
		map.lines[index].parent_index = index - 1;
	assert(scenario_load("test") && fixups == 1);
	map.definition.vocalizations.count++;
	assert(!scenario_load("test") && unloads == 1);
	map.definition.vocalizations.count--;
	map.lines[0].parent_index = k_max_vocalizations;
	assert(!scenario_load("test") && unloads == 2);
	map.lines[0].parent_index--;
	assert(!scenario_load("test") && unloads == 3 && fixups == 1);
	map.lines[0].parent_index = NONE;
	assert(scenario_load("test") && fixups == 2);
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
