"""Check object storage sizing and the TU pool caller on x86."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


class TUObjectStorage(unittest.TestCase):
    def test_storage(self):
        cpp = "objects/objects.cpp"
        h = "objects/objects.h"
        code = "\n".join((
            r"""
#include <assert.h>
#include <initializer_list>
#include <stdexcept>
#include <string.h>
#define OPENH2_NATIVE
#define csmemset memset
#define FLAG(n) (1L << (n))
#define DATUM_INDEX_TO_ABSOLUTE_INDEX(i) (i)
typedef unsigned char byte;
typedef unsigned short word;
typedef long e_object_type;
typedef long string_id;
typedef float real;
enum { NONE = -1, OBJECT_DEFINITION_TAG = 1, MODEL_DEFINITION_TAG, NUMBER_OF_OBJECT_TYPES = 1 };
""",
            section("cseries/cseries.h", "#define SHORT_MAX ", "\n"),
            section("cseries/cseries.h", "#define MASK(", "\n"),
            section("models/model_definitions.h", "enum\n{\n\tMODEL_ROOT_NODE_INDEX", "\n};"),
            section("models/render_model_definitions.h", "enum\n{\n\tMAXIMUM_NODES_PER_MODEL", "\n};"),
            section("models/models.h", "struct object_region_information\n", "\n};"),
            section("tag_files/tag_groups.h", "struct tag_block\n", "\n};"),
            section("models/model_definitions.h", "struct s_model_region\n", "\n};"),
            section("models/model_definitions.h", "struct s_model_permutation\n", "\n};"),
            section("models/model_definitions.h", "struct s_model_target_lock_on_data\n", "\n};"),
            section("models/model_definitions.h", "struct s_model_target\n", "\n};"),
            section("objects/damage.cpp", "enum\n{\n\tMAXIMUM_MODEL_TARGETS_PER_MODEL", "\n};"),
            section(h, "struct object_header_block_reference\n", "\n};"),
            section(h, "struct s_object_attachment\n", "\n};"),
            section(h, "struct object_damage_section\n", "\n};"),
            section(h, "#define OBJECT_HEADER_BLOCK_GET(", "\n"),
            section(h, "#define OBJECT_HEADER_BLOCK_GET_WITH_COUNT(", "\n"),
            r"""
struct object_datum { struct { object_header_block_reference node_matrices, region_information; } object; };
struct object_header_datum { short data_size; object_datum *datum; };
static struct { object_datum datum; byte bytes[SHORT_MAX]; } pool;
static object_header_datum live = {sizeof(object_datum), &pool.datum};
static object_header_datum *object_header_get(long) { return &live; }
static object_datum *object_get(long) { return live.datum; }
static int object_memory_pool;
static bool memory_pool_block_reallocate(int, void **, long size)
{
	assert(size <= SHORT_MAX);
	return true;
}
struct real_matrix4x3 { float values[13]; };
struct real_rgb_color { float values[3]; };
struct s_model_node {};
struct object_attachment_definition {};
struct object_change_color_definition {};
struct s_model_damage_section {};
struct s_model_damage_info { tag_block damage_sections; };
struct s_model_definition { tag_block runtime_regions, runtime_nodes, damage_info, targets; };
struct _object_definition { short type; tag_block attachments, change_colors; struct { long index; } model; };
struct object_definition { _object_definition object; };
static struct
{
	object_definition definition;
	s_model_definition model;
	s_model_region regions[MAXIMUM_REGIONS_PER_MODEL];
	s_model_permutation permutations[MAXIMUM_PERMUTATIONS_PER_MODEL_REGION];
	s_model_damage_info damage;
	s_model_target targets[MAXIMUM_MODEL_TARGETS_PER_MODEL];
	byte storage[SHORT_MAX];
} tags;
static struct cache_file_tag_instance { long group_tag, size; } global_tag_instances[] =
	{{1, sizeof(tags.definition)}, {2, sizeof(tags.model)}};
static void *tag_try_and_get_unsafe(long group, long index)
{
	if (index == 0 && group == OBJECT_DEFINITION_TAG) return &tags.definition;
	if (index == 1 && group == MODEL_DEFINITION_TAG) return &tags.model;
	return nullptr;
}
static auto *object_type_definition_get(long type) { assert(type == 0); static cache_file_tag_instance expected = {1, 0}; return &expected; }
static struct s_cache_file_header { long total_tags_size, tag_data_size; } header = {sizeof(tags), sizeof(tags)};
static auto *cache_files_get_header() { return &header; }
static auto *cache_file_globals_get_tags_header() { return &tags; }
""",
            f'#include "{(Path(__file__).resolve().parents[1] / "include/cache/cache_file_tag_blocks.h").as_posix()}"',
            section("objects/damage.cpp", "bool damage_model_targets_valid("),
            section(cpp, "static bool object_definition_blocks_valid("),
            section(cpp, "bool object_header_block_allocate("),
            section(cpp, "void object_get_region_information("),
            section(cpp, "real_matrix4x3 *object_get_node_matrices("),
            r"""
int main()
{
	_object_definition &object = tags.definition.object;
	object.model.index = NONE;
	assert(object_definition_blocks_valid(0));
	object.type = NUMBER_OF_OBJECT_TYPES;
	assert(!object_definition_blocks_valid(0));
	object.type = 0;
	global_tag_instances[0].group_tag = 2;
	assert(!object_definition_blocks_valid(0));
	global_tag_instances[0].group_tag = 1;
	object.model.index = 1;
	tags.model.runtime_nodes = {MAXIMUM_NODES_PER_MODEL, tags.storage};
	tags.model.targets = {MAXIMUM_MODEL_TARGETS_PER_MODEL, tags.targets};
	assert(object_definition_blocks_valid(0));
	tags.model.targets.count++;
	assert(!object_definition_blocks_valid(0));
	tags.model.targets.count--;
	tags.model.targets.address = nullptr;
	assert(!object_definition_blocks_valid(0));
	tags.model.targets.address = tags.targets;
	tags.model.runtime_regions = {MAXIMUM_REGIONS_PER_MODEL, tags.regions};
	tag_block &permutations = tags.regions[MAXIMUM_REGIONS_PER_MODEL - 1].permutations;
	permutations = {MAXIMUM_PERMUTATIONS_PER_MODEL_REGION, tags.permutations};
	assert(object_definition_blocks_valid(0));
	permutations.count++;
	assert(!object_definition_blocks_valid(0));
	permutations.count--;
	permutations.address = nullptr;
	assert(!object_definition_blocks_valid(0));
	permutations.address = tags.permutations;
	tags.model.damage_info = {1, &tags.damage};
	assert(object_definition_blocks_valid(0));
	for (tag_block *block : {&tags.model.runtime_nodes, &tags.model.runtime_regions})
	{
		block->count++;
		assert(!object_definition_blocks_valid(0));
		block->count--;
	}
	object.attachments = {SHORT_MAX / (long)sizeof(s_object_attachment), tags.storage};
	object.change_colors = {SHORT_MAX / (long)(2 * sizeof(real_rgb_color)), tags.storage};
	tags.damage.damage_sections = {SHORT_MAX / (long)sizeof(object_damage_section), tags.storage};
	assert(object_definition_blocks_valid(0));
	for (tag_block *block : {&object.attachments, &object.change_colors, &tags.damage.damage_sections})
	{
		block->count++;
		assert(!object_definition_blocks_valid(0));
		block->count--;
	}

	short available = SHORT_MAX - live.data_size - MASK(4);
	assert(!object_header_block_allocate(0, 0, available + 1, 4));
	assert(!object_header_block_allocate(0, 0, -1, 0));
	assert(!object_header_block_allocate(0, live.data_size, 0, 0));
	assert(!object_header_block_allocate(0, 0, 1, 8));
	assert(live.data_size == sizeof(object_datum));
	assert(object_header_block_allocate(0, 0, available, 4));
	assert(live.data_size == SHORT_MAX);
	long count;
	try { object_get_node_matrices(0, &count); assert(false); }
	catch (std::runtime_error const &) {}
	pool.datum.object.node_matrices.size = MAXIMUM_NODES_PER_MODEL * sizeof(real_matrix4x3);
	assert(object_get_node_matrices(0, &count) && count == MAXIMUM_NODES_PER_MODEL);
	auto &regions = pool.datum.object.region_information;
	regions.offset = sizeof(object_datum);
	regions.size = (MAXIMUM_REGIONS_PER_MODEL + 1) * (2 + sizeof(object_region_information));
	try { object_get_region_information(0, &count, nullptr, nullptr, nullptr); assert(false); }
	catch (std::runtime_error const &) {}
	regions.size -= 2 + sizeof(object_region_information);
	object_get_region_information(0, &count, nullptr, nullptr, nullptr);
	assert(count == MAXIMUM_REGIONS_PER_MODEL);
}
""",
        ))
        for checks in ("#define DEBUG\n#define match_assert(f,l,x) assert(x)", "#define match_assert(...) ((void)0)"):
            with self.subTest(checks=checks):
                run_probe(checks + "\n" + code)
