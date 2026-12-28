"""Exercise the TU sky window caller with isolated model data."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


class TUSky(unittest.TestCase):
    def test_sky_model(self):
        source = "render/render_sky.cpp"
        code = "\n".join((
            r"""
#include <assert.h>
#include <stdexcept>
#define OPENH2_NATIVE
#define match_assert(file, line, expression) assert(expression)
#define RENDER_MODEL_DEFINITION_TAG 1
typedef float real;
typedef unsigned char byte;
struct real_matrix4x3 {};
struct real_orientation {};
""",
            section("tag_files/tag_groups.h", "struct tag_block\n", "\n};"),
            section("models/render_model_definitions.h", "enum\n{\n\tMAXIMUM_NODES_PER_MODEL", "\n};"),
            section(source, "enum\n{\n\tMAXIMUM_NODES_PER_SKY_MODEL", "static s_render_sky_globals render_sky_globals;"),
            section("scenario/sky_definitions.h", "struct s_sky_shader_function\n", "\n};"),
            r"""
struct render_model_node { long index; };
struct render_model_region { long index; };
struct render_model_definition { tag_block nodes, regions; };
struct s_sky_definition { struct { long index; } render_model; tag_block shader_functions; };
static struct
{
	render_model_node nodes[MAXIMUM_NODES_PER_SKY_MODEL];
	render_model_region regions[MAXIMUM_REGIONS_PER_MODEL];
	s_sky_shader_function functions[MAXIMUM_SHADER_FUNCTIONS_PER_SKY];
} map;
struct s_cache_file_header { long total_tags_size, tag_data_size; };
static s_cache_file_header header = {sizeof(map), sizeof(map)};
static auto *cache_files_get_header() { return &header; }
static auto *cache_file_globals_get_tags_header() { return &map; }
#include "cache/cache_file_tag_blocks.h"
static render_model_definition model = {{MAXIMUM_NODES_PER_SKY_MODEL - 1, map.nodes}, {MAXIMUM_REGIONS_PER_MODEL, map.regions}};
static s_sky_definition sky = {{0}, {MAXIMUM_SHADER_FUNCTIONS_PER_SKY, map.functions}};
static struct { bool visible_sky_model; short visible_sky_index; } render = {true, 0};
static bool render_sky_visible() { return true; }
static auto *scenario_get_sky_definition(short, void *) { return &sky; }
static void *tag_get(long, long) { return &model; }
static long orientations;
static void model_get_node_orientations(render_model_definition const *, long count, real_orientation *)
{
	orientations += count;
}
static void *global_origin3d, *global_forward3d, *global_up3d;
static void model_node_matrices_from_orientations(render_model_definition const *, long count, real_matrix4x3 *,
	long nodes, real_orientation *, void *, void *, void *) { assert(count == nodes); }
""",
            section(source, "static void render_sky_check_model("),
            section(source, "void render_sky_prepare_for_window("),
            r"""
int main()
{
	auto reject = [] {
		long before = orientations;
		try { render_sky_prepare_for_window(); assert(false); }
		catch (std::runtime_error const &) {}
		assert(orientations == before);
		assert(!render_sky_globals.node_matrices_valid && !render_sky_globals.node_matrix_count);
	};
	render_sky_prepare_for_window();
	assert(render_sky_globals.node_matrices_valid && orientations == model.nodes.count);
	model.nodes.count++;
	reject();
	model.nodes.count--;
	model.regions.count++;
	reject();
	model.regions.count--;
	sky.shader_functions.count++;
	reject();
	sky.shader_functions.count--;
	model.regions.address = nullptr;
	reject();
	model.regions.address = map.regions;
	render_sky_prepare_for_window();
	assert(render_sky_globals.node_matrices_valid && render_sky_globals.node_matrix_count == model.nodes.count);
}
""",
        ))
        run_probe(code, includes=[Path(__file__).resolve().parents[1] / "include"])
