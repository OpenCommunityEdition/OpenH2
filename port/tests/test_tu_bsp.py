"""Check TU BSP reads and tag publication with an isolated map allocation."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section
from test_tu_cache import PORT, tag_sections_source


class TUStructureBSP(unittest.TestCase):
    def test_bsp_load(self):
        cache = "cache/cache_files.cpp"
        structure = "structures/structure_bsp_definitions.h"
        source = "\n".join((
            "#include <stdexcept>",
            tag_sections_source(),
            section(cache, "struct s_cache_file_structure_bsp_header\n", "\n};"),
            section("memory/data.h", "#define DATUM_INDEX_TO_IDENTIFIER(", "\n"),
            section("tag_files/tag_group_tags.h", "#define STRUCTURE_BSP_TAG ", "\n"),
            section("tag_files/tag_group_tags.h", "#define STRUCTURE_LIGHTMAP_TAG ", "\n"),
            section("tag_files/tag_groups.h", "struct tag_reference\n", "\n};"),
            section("tag_files/tag_groups.h", "struct tag_block\n", "\n};"),
            section("tag_files/tag_groups.h", "#ifdef DEBUG\n#define TAG_BLOCK_GET_ELEMENT", "\n#endif"),
            "typedef unsigned short word; typedef float real;",
            section("cseries/cseries.h", "#define LONG_BITS ", "\n"),
            section("cseries/cseries.h", "#define LONG_BITS_BITS ", "\n"),
            section("cseries/cseries.h", "#define BIT_VECTOR_SIZE_IN_LONGS(", "\n"),
            section("structures/structure_audibility.h", "enum\n{\n\tk_maximum_door_occluders", "\n};\n\n/* ---------- prototypes */"),
            section("scenario/scenario.h", "struct scenario_structure_bsp_reference\n", "\n};"),
            section(structure, "enum\n{\n\tMAXIMUM_CLUSTERS_PER_STRUCTURE", "\n};"),
            section(structure, "enum\n{\n\tk_maximum_instance_geometry_instances_per_structure_bsp", "\n};"),
            section(structure, "enum\n{\n\tMAXIMUM_WEATHER_PALETTE_ENTRIES_PER_STRUCTURE", "\n};"),
            section("render/render_weather.cpp", "enum\n{\n\tk_maximum_visible_weather_systems", "\n};"),
            section("physics/collision_bsp_definitions.h", "enum\n{\n\tMAXIMUM_VERTICES_PER_COLLISION_SURFACE", "\n};"),
            r"""
/* Keep the blocks touched by the loader. No geometry or device services run here. */
struct real_point3d { float x, y, z; };
struct collision_surface { long value; };
struct collision_edge { long value; };
struct collision_vertex { real_point3d point; };
struct structure_collision_material { long value; };
struct collision_bsp { struct { tag_block planes; } bsp3d; tag_block surfaces, edges, vertices; };
struct structure_instanced_geometry_definition { collision_bsp bsp; tag_block bsp_physics; };
struct structure_instanced_geometry_instance { short definition_block_index; };
struct structure_cluster { tag_block portal_indices, instanced_geometry_indices; short weather_palette_index; };
struct structure_weather_palette_entry { long value; };
struct structure_weather_polyhedron { tag_block planes; };
struct real_plane3d { float a, b, c, d; };
struct cluster_portal { short cluster_indices[2]; tag_block vertices; };
struct structure_background_sound_palette_entry { long value; };
struct structure_sound_environment_palette_entry { long value; };
struct s_structure_sound_cluster { tag_block portal_designators; };
struct structure_lightmap { tag_block groups; };
struct structure_bsp
{
	tag_block collision_bsp, collision_materials, instanced_geometry_definitions, instanced_geometry_instances;
	tag_block cluster_portals, clusters, weather_palette, weather_polyhedra, audibility;
	tag_block background_sound_palette, sound_environment_palette, ambience_sound_clusters, reverb_sound_clusters;
};
#include "cache/cache_file_structure_bsp.h"

static_assert((long)c_cache_file_structure_bsp::k_maximum_visible_weather_systems == k_maximum_visible_weather_systems);
static_assert((long)c_cache_file_structure_bsp::MAXIMUM_WEATHER_POLYHEDRA_PER_STRUCTURE == MAXIMUM_WEATHER_POLYHEDRA_PER_STRUCTURE);

struct s_test_bsp
{
	s_cache_file_structure_bsp_header header;
	structure_bsp structure;
	structure_lightmap lightmap;
	collision_bsp collision;
	structure_instanced_geometry_definition definition;
	structure_instanced_geometry_instance instance;
	structure_cluster clusters[2];
	cluster_portal portal;
	real_point3d vertices[MAXIMUM_VERTICES_PER_CLUSTER_PORTAL];
	s_structure_sound_cluster sound;
	s_structure_audibility audibility;
	unsigned long clusters_to_doors[2 * BIT_VECTOR_SIZE_IN_LONGS(k_maximum_door_occluders_per_structure_bsp)];
	unsigned long doors_to_clusters[2 * k_maximum_door_occluders_per_structure_bsp];
	char door_indices[k_maximum_door_occluders_per_structure_bsp];
	unsigned long deafening;
	byte distance;
	structure_weather_palette_entry weather[MAXIMUM_WEATHER_PALETTE_ENTRIES_PER_STRUCTURE];
	structure_weather_polyhedron shapes[MAXIMUM_WEATHER_POLYHEDRA_PER_STRUCTURE];
	short link;
	word instance_index;
};
static_assert(sizeof(s_test_bsp) <= 4096);
static struct
{
	byte table[2048];
	s_test_bsp bsp;
	byte padding[4096 - sizeof(s_test_bsp)];
} map;
static cache_file_tag_instance *global_tag_instances;
static bool writable, readable;
static long reads, flushes;
static void geometry_cache_flush_tag(long) { assert(writable); flushes++; }
static void cache_files_enable_writes() { assert(!writable); writable = true; }
static void cache_files_disable_writes() { assert(writable); writable = false; }
static bool cache_file_blocking_read(long, long, long size, void *out)
{
	assert(writable && size == 4096 && out == &map.bsp);
	reads++;
	return readable;
}
struct s_scenario_verification_failure {};
static void cache_file_verification_update(void *, long) {}
static void cache_file_verification_finish() {}
static bool cache_file_verify_scenario_signature(s_scenario_verification_failure *) { return true; }
static void online_cheater_record_local_detection(void *, long) { assert(false); }
enum { _error_silent = 1 };
""",
            section(cache, "static cache_file_tag_instance *cache_file_tag_instance_try_and_get_unsafe(long tag_index)\n{"),
            section(cache, "static cache_file_tag_instance *cache_file_tag_instance_get(long tag_index)\n{"),
            section(cache, "static bool cache_file_structure_bsp_reference_valid("),
            section(cache, "bool scenario_structure_bsp_load("),
            section(cache, "void scenario_structure_bsp_unload("),
            r"""
int main()
{
	cache_file_tag_instance slots[] = {{STRUCTURE_BSP_TAG, 0x10000}, {STRUCTURE_LIGHTMAP_TAG, 0x10001}};
	cache_file_tags_header tags = {};
	tags.tag_count = NUMBEROF(slots);
	tags.tag_instances = global_tag_instances = slots;
	auto &cache = g_cache_file_globals;
	cache.tags_loaded = true;
	cache.tags_header = &tags;
	cache.tag_cache_base_address = &map;
	cache.header.size = sizeof(map);
	cache.header.tags_header_size = sizeof(map.table);
	cache.header.total_tags_size = sizeof(map);

	scenario_structure_bsp_reference reference = {};
	auto &data = map.bsp;
	reference.offset = sizeof(map.table);
	reference.size = 4096;
	reference.address = &data;
	reference.structure_bsp.index = slots[0].tag_index;
	reference.structure_lightmap.index = slots[1].tag_index;
	data.header = {4096, &data.structure, &data.lightmap, k_cache_file_structure_bsp_header_signature};
	data.structure.collision_bsp = {1, &data.collision};
	data.structure.instanced_geometry_definitions = {1, &data.definition};
	data.structure.instanced_geometry_instances = {1, &data.instance};
	data.structure.clusters = {2, data.clusters};
	data.structure.cluster_portals = {1, &data.portal};
	data.portal.cluster_indices[1] = 1;
	data.portal.vertices = {NUMBEROF(data.vertices), data.vertices};
	data.clusters[0].weather_palette_index = data.clusters[1].weather_palette_index = NONE;
	data.clusters[0].portal_indices = {1, &data.link};
	data.clusters[1].instanced_geometry_indices = {1, &data.instance_index};

	auto reject = [] (scenario_structure_bsp_reference *ref)
	{
		assert(!scenario_structure_bsp_load(0, ref));
		assert(!writable && !g_cache_file_globals.structure_bsp_header);
		assert(!global_tag_instances[0].base_address && !global_tag_instances[1].base_address);
	};
	readable = true;
	assert(scenario_structure_bsp_load(0, &reference));
	assert(!writable && cache.structure_bsp_header == &data.header);
	assert(!scenario_structure_bsp_load(0, &reference) && reads == 1);
	assert(slots[0].base_address == &data.structure && slots[1].base_address == &data.lightmap);
	scenario_structure_bsp_unload(0, &reference);
	assert(!writable && flushes == 2 && !cache.structure_bsp_header);
	assert(!slots[0].base_address && !slots[1].base_address);
	reads = 0;
	readable = false;
	reference.address = &map;
	reject(&reference);
	reference.address = &data;
	reference.size++;
	reject(&reference);
	reference.size--;
	reference.structure_lightmap.index = slots[0].tag_index;
	reject(&reference);
	reference.structure_lightmap.index = slots[1].tag_index;
	assert(!reads);
	reject(&reference);
	assert(reads == 1);
	readable = true;
	data.header.structure_lightmap = map.table;
	reject(&reference);
	data.header.structure_lightmap = &data.lightmap;
	data.structure.clusters.count = MAXIMUM_CLUSTERS_PER_STRUCTURE + 1;
	reject(&reference);
	data.structure.clusters.count = 2;
	data.portal.vertices.count++;
	reject(&reference);
	data.portal.vertices.count--;
	data.link = 1;
	reject(&reference);
	data.link = 0;
	data.portal.cluster_indices[1] = 2;
	reject(&reference);
	data.portal.cluster_indices[1] = 1;
	data.clusters[0].portal_indices.count = 3;
	reject(&reference);
	data.clusters[0].portal_indices.count = 1;
	data.clusters[1].instanced_geometry_indices.count = 2;
	reject(&reference);
	data.clusters[1].instanced_geometry_indices.count = 1;
	data.instance_index = 1;
	reject(&reference);
	data.instance_index = 0;
	data.clusters[0].weather_palette_index = 0;
	reject(&reference);
	data.structure.weather_palette = {NUMBEROF(data.weather), data.weather};
	data.clusters[0].weather_palette_index = k_maximum_visible_weather_systems;
	reject(&reference);
	data.clusters[0].weather_palette_index--;
	data.structure.weather_polyhedra = {NUMBEROF(data.shapes) + 1, data.shapes};
	reject(&reference);
	data.structure.weather_polyhedra.count--;
	data.shapes[0].planes = {1, map.table};
	reject(&reference);
	data.shapes[0].planes = {};
	data.collision.edges = {1, map.table};
	reject(&reference);
	data.collision.edges = {};
	data.definition.bsp.vertices = {1, map.table};
	reject(&reference);
	data.definition.bsp.vertices = {};
	data.structure.audibility = {1, &data.audibility};
	data.audibility.door_occluder_count = k_maximum_door_occluders_per_structure_bsp;
	data.audibility.cluster_door_portal_encoded_pas = {NUMBEROF(data.clusters_to_doors), data.clusters_to_doors};
	data.audibility.door_portals_encoded_pas = {NUMBEROF(data.doors_to_clusters), data.doors_to_clusters};
	data.audibility.door_to_machine_door_index_mapping = {NUMBEROF(data.door_indices), data.door_indices};
	data.audibility.cluster_to_cluster_encoded_distances = {1, &data.distance};
	data.audibility.ai_deafening_encoded_pas = {1, &data.deafening};
	data.audibility.door_occluder_count++;
	reject(&reference);
	data.audibility.door_occluder_count--;
	data.audibility.cluster_door_portal_encoded_pas.count--;
	reject(&reference);
	data.audibility.cluster_door_portal_encoded_pas.count++;
	data.structure.ambience_sound_clusters = {1, &data.sound};
	data.sound.portal_designators = {1, map.table};
	reject(&reference);
	data.sound.portal_designators.address = &data.link;
	data.structure.sound_environment_palette = {1, map.table};
	reject(&reference);
	data.structure.sound_environment_palette = {};
	assert(scenario_structure_bsp_load(0, &reference));
	assert(!writable && cache.structure_bsp_header == &data.header);
	assert(slots[0].base_address == &data.structure && slots[1].base_address == &data.lightmap);
	scenario_structure_bsp_unload(0, &reference);
	reference.structure_lightmap.index = NONE;
	data.header.structure_lightmap = nullptr;
	assert(scenario_structure_bsp_load(0, &reference));
	assert(slots[0].base_address == &data.structure && !slots[1].base_address);
	scenario_structure_bsp_unload(0, &reference);
	assert(!writable && flushes == 5 && !cache.structure_bsp_header && !slots[0].base_address);
}
""",
        ))
        run_probe(source, includes=[PORT / "include"])
