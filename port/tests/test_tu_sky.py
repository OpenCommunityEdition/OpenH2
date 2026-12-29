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
#define RENDER_MODEL_DEFINITION_TAG 1
typedef float real;
typedef unsigned char byte;
struct real_matrix4x3 { long depth; };
struct real_orientation {};
""",
            section("tag_files/tag_groups.h", "struct tag_block\n", "\n};"),
            section("models/model_definitions.h", "enum\n{\n\tMODEL_ROOT_NODE_INDEX", "\n};"),
            section("cseries/cseries.h", "#define VALID_INDEX(", "\n"),
            section("models/render_model_definitions.h", "enum\n{\n\tMAXIMUM_NODES_PER_MODEL", "\n};"),
            section(source, "enum\n{\n\tMAXIMUM_NODES_PER_SKY_MODEL", "static s_render_sky_globals render_sky_globals;"),
            section("scenario/sky_definitions.h", "struct s_sky_shader_function\n", "\n};"),
            r"""
#define NONE (-1)
struct render_model_node { short parent_node_index, first_child_node_index, next_sibling_node_index; };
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
#define TAG_BLOCK_GET_ELEMENT(b,i,t) (assert(VALID_INDEX(i,(b)->count)), (t *)(b)->address+(i))
#define NUMBEROF(a) (sizeof(a) / sizeof((a)[0]))
struct real_point3d {};
struct real_vector3d {};
static real_point3d origin, *global_origin3d = &origin;
static real_vector3d forward, up, *global_forward3d = &forward, *global_up3d = &up;
static void matrix4x3_from_point_and_vectors(real_matrix4x3 *m, ...) { m->depth = 0; }
static void matrix4x3_from_orientation(real_matrix4x3 *m, real_orientation const *) { m->depth = 1; }
static void matrix4x3_multiply(real_matrix4x3 const *a, real_matrix4x3 const *b, real_matrix4x3 *result)
{
	result->depth = a->depth + b->depth;
}
""",
            section("models/models.cpp", "void model_node_matrices_from_orientations("),
            section(source, "static bool render_sky_nodes_valid("),
            section(source, "static void render_sky_check_model("),
            section(source, "void render_sky_prepare_for_window("),
            r"""
int main()
{
	for (short i = 0; i < model.nodes.count; i++)
	{
		map.nodes[i].parent_node_index = i ? 0 : NONE;
		map.nodes[i].first_child_node_index = i ? NONE : 1;
		map.nodes[i].next_sibling_node_index = i && i + 1 < model.nodes.count ? i + 1 : NONE;
	}
	auto reject = [] {
		long before = orientations;
		try { render_sky_prepare_for_window(); assert(false); }
		catch (std::runtime_error const &) {}
		assert(orientations == before);
		assert(!render_sky_globals.node_matrices_valid && !render_sky_globals.node_matrix_count);
	};
	render_sky_prepare_for_window();
	assert(render_sky_globals.node_matrices_valid && orientations == model.nodes.count);
	assert(render_sky_globals.node_matrices[model.nodes.count - 1].depth == 2);
	map.nodes[1].parent_node_index = NONE;
	reject();
	map.nodes[1].parent_node_index = 0;
	map.nodes[1].next_sibling_node_index = 1;
	reject();
	map.nodes[1].next_sibling_node_index = (short)model.nodes.count;
	reject();
	map.nodes[1].next_sibling_node_index = NONE;
	reject();
	map.nodes[1].next_sibling_node_index = 2;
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
	map.nodes[1].next_sibling_node_index = NONE;
	map.nodes[1].first_child_node_index = 2;
	for (short i = 2; i < model.nodes.count; i++)
		map.nodes[i].parent_node_index = 1;
	render_sky_prepare_for_window();
	assert(render_sky_globals.node_matrices_valid && render_sky_globals.node_matrix_count == model.nodes.count);
	assert(render_sky_globals.node_matrices[model.nodes.count - 1].depth == 3);
}
""",
        ))
        for checks in ("#define DEBUG\n#define match_assert(f,l,x) assert(x)", "#define match_assert(...) ((void)0)"):
            with self.subTest(checks=checks):
                run_probe(checks + "\n" + code, includes=[Path(__file__).resolve().parents[1] / "include"])
