"""Exercise TU matrix selection with isolated model and section storage."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


class TUSkinning(unittest.TestCase):
    def test_matrices(self):
        cpp = "models/model_skinning.cpp"
        h = "models/render_model_definitions.h"
        source = "\n".join((
            r"""
#include <cassert>
#include <cmath>
#include <cstring>
#include <stdexcept>
#define OPENH2_NATIVE
#define NONE (-1)
#define MIN(a,b) ((a)<(b)?(a):(b))
#define NUMBEROF(a) (sizeof(a)/sizeof((a)[0]))
#define TEST_BIT(a,b) ((a)&(1U<<(b)))
#define TAG_BLOCK_GET_ELEMENT(b,i,t) (assert(VALID_INDEX(i,(b)->count)),(t *)(b)->address+(i))
#define csmemset std::memset
#define _mm_prefetch(...) ((void)0)
using byte = unsigned char;
using word = unsigned short;
using real = float;
static real const _real_epsilon = 0.0001f;
struct real_vector4d { real x; };
struct real_matrix4x3 { real position; };
""",
            section("cseries/cseries.h", "#define VALID_INDEX(", "\n"),
            section("tag_files/tag_groups.h", "struct tag_block\n", "\n};"),
            section(h, "enum\n{\n\tMAXIMUM_NODES_PER_MODEL", "\n};"),
            section(h, "enum\n{\n\t_render_model_force_node_maps_bit", "\n};"),
            section("models/model_skinning.h", "enum\n{\n\tk_maximum_skinning_nodes_per_section",
                    "s_model_skinning_matrix matrices[k_maximum_skinning_matrices];\n};"),
            r"""
enum { MAXIMUM_NODES_PER_GEOMETRY_VERTEX = 4 };
struct render_model_node { real_matrix4x3 default_inverse_matrix; long default_translation, default_rotation; };
struct render_model_region {};
struct render_model_section_data { tag_block node_map; };
struct geometry_block_info { long section_data_size, resource_data_size; bool runtime_section_data_valid; long runtime_cache_block_index; };
struct render_model_section
{
	struct { byte node_map_size, hardware_node_count; } section_info;
	tag_block section_data;
	geometry_block_info block_info;
};
struct render_model_definition
{
	tag_block nodes, regions, sections, section_groups;
	char section_group_indices[NUMBER_OF_GEOMETRY_DETAIL_LEVELS];
	word flags;
};
""",
            section(h, "struct render_model_section_group\n", "\n};"),
            section(h, "struct render_model_compound_node\n", "\n};"),
            r"""
static struct
{
	render_model_node nodes[MAXIMUM_NODES_PER_MODEL];
	render_model_region regions[MAXIMUM_REGIONS_PER_MODEL];
	render_model_compound_node compound[k_maximum_skinning_matrices];
	render_model_section_group group;
	render_model_section section;
	render_model_section_data data;
	byte indices[k_maximum_skinning_nodes_per_section + 1];
} tags;
static render_model_definition model;
struct s_cache_file_header { long total_tags_size, tag_data_size; };
static s_cache_file_header header = {sizeof(tags), sizeof(tags)};
static auto *cache_files_get_header() { return &header; }
static auto *cache_file_globals_get_tags_header() { return &tags; }
#include "cache/cache_file_tag_blocks.h"
static bool cached, debug_render_model_skinning_disable;
static bool geometry_cache_in_use() { return cached; }
static auto *render_model_definition_get(long) { return &model; }
static auto *render_model_section_get_cached_section_data(render_model_section const *) { return &tags.data; }
static real_matrix4x3 const *object_compute_render_time_node_matrices(...) { assert(false); return nullptr; }
static void matrix4x3_translation(...) { assert(false); }
static void matrix4x3_from_point_and_quaternion(...) { assert(false); }
static void matrix4x3_multiply(real_matrix4x3 const *m, real_matrix4x3 const *, real_matrix4x3 *out) { *out = *m; }
static void model_skinning_matrix_from_real_matrix4x3(s_model_skinning_matrix *dst, real_matrix4x3 const *m)
{
	*dst = {};
	dst->x.x = m->position;
}
static void offset_vector4d(real_vector4d const *a, real_vector4d const *b, real w, real_vector4d *out)
{
	out->x = a->x + b->x * w;
}
""",
            section(cpp, "static bool render_model_skinning_nodes_valid(", "\n}\n#endif").split("#endif")[0],
            section(cpp, "long render_model_get_skinning_matrix_count("),
            section(cpp, "long render_model_build_skinning_for_base_nodes("),
            section(cpp, "void render_model_build_skinning("),
            r"""
int main()
{
	static real_matrix4x3 nodes[MAXIMUM_NODES_PER_MODEL] = {{2}, {4}};
	static s_model_skinning result;
	byte sections[MAXIMUM_REGIONS_PER_MODEL] = {};
	model.nodes = {2, tags.nodes};
	model.regions = {1, tags.regions};
	model.section_groups = {1, &tags.group};
	model.sections = {1, &tags.section};
	tags.group.compound_nodes = {1, tags.compound};
	tags.compound[0] = {{0, 1, 255, 255}, {0.5f, 0.5f}};
	tags.section.section_info.node_map_size = 1;
	tags.section.section_data = {1, &tags.data};
	tags.section.block_info = {sizeof(tags.data), sizeof(tags.indices), true, 0};
	tags.data.node_map = {1, tags.indices};
	tags.indices[0] = 2;
	auto draw = [&](long count) {
		render_model_build_skinning(NONE, 0, nodes, sections, 0, false, count, &result);
	};
	auto reject = [&](long count) {
		s_model_skinning before;
		std::memcpy(&before, &result, sizeof(result));
		try { draw(count); assert(false); }
		catch (std::runtime_error const &) {}
		assert(!std::memcmp(&result, &before, sizeof(result)));
	};
	draw(4);
	assert(result.base_node_matrix_count == 3 && result.matrices[3].x.x == 3);
	tags.data.node_map.count = tags.section.section_info.node_map_size = 0;
	draw(3);
	assert(!result.regions[0].first_matrix_index && result.regions[0].matrix_count == 2);
	tags.data.node_map.count = tags.section.section_info.node_map_size = 1;
	model.flags = 1 << _render_model_force_node_maps_bit;
	cached = true;
	draw(2);
	assert(result.base_node_matrix_count == 1 && result.matrices[1].x.x == 3);
	reject(1);
	tags.section.block_info.runtime_section_data_valid = false;
	reject(2);
	tags.section.block_info.runtime_section_data_valid = true;
	tags.section.block_info.runtime_cache_block_index = NONE;
	reject(2);
	tags.section.block_info.runtime_cache_block_index = 0;
	tags.indices[0] = 3;
	reject(2);
	tags.indices[0] = 2;
	tags.section.block_info.resource_data_size = 0;
	reject(2);
	tags.section.block_info.resource_data_size = sizeof(tags.indices);
	tags.data.node_map.count = 0;
	reject(2);
	tags.data.node_map.count = 1;
	sections[0] = 1;
	reject(2);
	sections[0] = 0;
	tags.compound[0].node_indices[1] = 2;
	reject(2);
	tags.compound[0].node_indices[1] = 1;
	model.nodes.count = MAXIMUM_NODES_PER_MODEL;
	reject(2);
	model.nodes.count--;
	draw(2);
	model.flags = 0;
	tags.group.compound_nodes.count = 0;
	long const limit = k_maximum_skinning_nodes_per_section;
	model.nodes.count = limit + 1;
	tags.data.node_map.count = tags.section.section_info.node_map_size = limit;
	draw(model.nodes.count + limit);
	assert(result.regions[0].matrix_count == limit);
	tags.data.node_map.count = tags.section.section_info.node_map_size = limit + 1;
	reject(model.nodes.count + limit + 1);
	tags.data.node_map.count = tags.section.section_info.node_map_size = 0;
	tags.section.section_info.hardware_node_count = limit;
	draw(model.nodes.count);
	assert(result.regions[0].matrix_count == limit);
	tags.section.section_info.hardware_node_count = limit + 1;
	reject(model.nodes.count);
	tags.section.section_info.hardware_node_count = 0;
	draw(model.nodes.count);
	assert(result.regions[0].matrix_count == limit);
	model.nodes.count = MAXIMUM_NODES_PER_MODEL;
	model.regions.count = MAXIMUM_REGIONS_PER_MODEL;
	tags.data.node_map.count = tags.section.section_info.node_map_size = k_maximum_skinning_nodes_per_section;
	draw(k_maximum_skinning_matrices);
	assert(result.matrices[k_maximum_skinning_matrices - 1].x.x == 2);
	tags.group.compound_nodes.count++;
	reject(k_maximum_skinning_matrices);
	tags.group.compound_nodes.count--;
	draw(k_maximum_skinning_matrices);
}
""",
        ))
        for checks in ("#define DEBUG\n#define match_assert(f,l,x) assert(x)", "#define match_assert(...) ((void)0)"):
            with self.subTest(checks=checks):
                run_probe(checks + "\n" + source, includes=[Path(__file__).resolve().parents[1] / "include"],
                          ms_extensions=True)
