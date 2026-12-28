"""Exercise the TU animation data accessor with isolated tag and cache storage."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


class TUAnimationData(unittest.TestCase):
    def test_animation_blocks(self):
        definitions = "animations/animation_definitions.cpp"
        constants = "animations/animation_constants.h"
        source = "\n".join((
            r"""
#include <assert.h>
#include <stdexcept>
#include <string.h>
#define OPENH2_NATIVE
#define NONE (-1)
#define match_assert(file, line, expression) assert(expression)
#define TEST_FLAG(flags, bit) ((flags) & (1 << (bit)))
typedef unsigned char byte;
typedef float real;
typedef long string_id;
""",
            section("cseries/cseries.h", "#define LONG_BITS ", "\n"),
            section("cseries/cseries.h", "#define LONG_BITS_BITS ", "\n"),
            section("cseries/cseries.h", "#define BIT_VECTOR_SIZE_IN_LONGS(", "\n"),
            section("tag_files/tag_groups.h", "struct tag_block\n", "\n};"),
            section("tag_files/tag_groups.h", "struct tag_data\n", "\n};"),
            section("tag_files/tag_groups.h", "#ifdef DEBUG\n#define TAG_BLOCK_GET_ELEMENT", "\n#endif"),
            section(constants, "enum\n{\n\tk_max_nodes_per_animation", "\n};"),
            section(constants, "enum e_orientation_components\n", "\n};"),
            section("animations/animation_definitions.h", "enum e_animation_internal_flags\n", "\n};"),
            section("animations/animation_data.h", "class c_animation_data_sizes\n", "\n};"),
            section("animations/animation_compute_orientations.h", "struct s_animation_codec_header\n", "\n};"),
            section("animations/codecs/animation_codecs.h", "enum e_animation_codec_types\n", "\n};"),
            section("cache/animation_cache.h", "struct s_animation_block_info\n", "\n};"),
            section("units/vehicles.h", "enum\n{\n\tMAXIMUM_NUMBER_OF_SUSPENSION_ANIMATIONS", "\n};"),
            section("animations/animation_id.h", "class c_animation_id\n", "\n};"),
            section("animations/animation_definitions.h", "class c_vehicle_suspension\n", "\n};"),
            section("animations/animation_definitions.h", "class suspension_animation_iterator\n", "\n};"),
            r"""
#define _string_id_invalid NONE
struct c_model_animation
{
	string_id name;
	byte node_count, internal_flags;
	long parent_graph_block_index, parent_graph_block_offset;
	tag_data animation_tag_data;
	c_animation_data_sizes data_sizes;
};
struct c_model_animation_graph
{
	struct { tag_block animations; } resources;
	struct { tag_block suspensions; } contents;
	bool find_next_vehicle_suspension(suspension_animation_iterator *iterator) const;
	void precache_animation(c_animation_id) const { assert(false); }
	tag_block animation_cache_blocks;
	c_model_animation const *get_local_animation(long index) const;
	byte const *get_animation_data_address_from_local_animation(long index) const;
};
struct s_cache_file_header { long total_tags_size, tag_data_size; };
struct
{
	c_model_animation_graph graph;
	c_model_animation animation;
	s_animation_block_info block;
	s_animation_codec_header codec;
	unsigned long flags[k_total_orientation_components];
	c_vehicle_suspension suspensions[MAXIMUM_NUMBER_OF_SUSPENSION_ANIMATIONS];
} map;
static s_cache_file_header header = {sizeof(map), sizeof(map) - sizeof(map.graph)};
static s_cache_file_header const *cache_files_get_header() { return &header; }
static void *cache_file_globals_get_tags_header() { return &map; }
#include "cache/cache_file_tag_blocks.h"
static long reads;
static bool available = true;
static void *animation_cache_retrieve_data(s_animation_block_info *block, string_id)
{
	assert(block == &map.block);
	++reads;
	return available ? &map.codec : nullptr;
}
static void *tag_data_get_pointer(tag_data const *data, long, long) { return data->address; }
""",
            section(definitions, "c_model_animation const *c_model_animation_graph::get_local_animation("),
            section(definitions, "void suspension_animation_iterator::clear("),
            section(definitions, "bool c_model_animation_graph::find_next_vehicle_suspension("),
            section(definitions, "static bool animation_data_sizes_valid("),
            section(definitions, "static bool animation_codec_header_valid("),
            section(definitions, "byte const *c_model_animation_graph::get_animation_data_address_from_local_animation("),
            r"""
static bool loaded()
{
	try
	{
		return map.graph.get_animation_data_address_from_local_animation(0) == (byte *)&map.codec;
	}
	catch (std::runtime_error const &) { return false; }
}

int main()
{
	struct
	{
		char stationary, animated;
		short movement, pill, defaults;
		long raw, compressed;
	} sizes = {0, sizeof(map.flags), 0, 0, 0, 0, sizeof(map.codec)};
	static_assert(sizeof(sizes) == sizeof(map.animation.data_sizes));
	memcpy(&map.animation.data_sizes, &sizes, sizeof(sizes));
	map.graph.resources.animations = {1, &map.animation};
	map.graph.animation_cache_blocks = {1, &map.block};
	map.animation.node_count = 1;
	map.animation.internal_flags = 1 << _animation_written_to_cache_bit;
	map.block.written_to_cache = true;
	map.block.animation_block_size = sizeof(map.codec) + sizeof(map.flags);
	map.codec.compression_type = _uncompressed_animated_data_codec;
	assert(loaded() && reads == 1);
	map.block.animation_block_size--;
	assert(!loaded() && reads == 1);
	map.block.animation_block_size++;
	map.animation.parent_graph_block_index++;
	assert(!loaded() && reads == 1);
	map.animation.parent_graph_block_index--;
	sizes.animated++;
	memcpy(&map.animation.data_sizes, &sizes, sizeof(sizes));
	assert(!loaded() && reads == 1);
	sizes.animated--;
	memcpy(&map.animation.data_sizes, &sizes, sizeof(sizes));
	map.codec.compression_type = k_total_animation_codecs;
	assert(!loaded() && reads == 2);
	map.codec.compression_type = _no_compression_codec;
	assert(!loaded() && reads == 3);
	map.codec.compression_type = k_total_animation_codecs - 1;
	assert(loaded() && reads == 4);
	available = false;
	assert(!loaded() && reads == 5);
	available = true;
	assert(loaded() && reads == 6);
	map.animation.internal_flags = 0;
	map.animation.animation_tag_data = {map.block.animation_block_size, &map.codec};
	assert(loaded() && reads == 6);
	sizes.stationary = sizes.animated;
	sizes.animated = 0;
	sizes.defaults = sizeof(map.codec);
	sizes.compressed = 0;
	memcpy(&map.animation.data_sizes, &sizes, sizeof(sizes));
	map.codec.compression_type = _uncompressed_static_data_codec;
	assert(loaded());
	map.codec.total_rotated_nodes = 2;
	assert(!loaded());
	map.codec.total_rotated_nodes = 1;
	assert(loaded());

	suspension_animation_iterator iterator;
	map.graph.contents.suspensions = {MAXIMUM_NUMBER_OF_SUSPENSION_ANIMATIONS, map.suspensions};
	for (long i = 0; i < MAXIMUM_NUMBER_OF_SUSPENSION_ANIMATIONS; i++)
	{
		assert(map.graph.find_next_vehicle_suspension(&iterator));
		assert(iterator.suspension_index == i);
	}
	assert(!map.graph.find_next_vehicle_suspension(&iterator));
	iterator.clear();
	map.graph.contents.suspensions.count++;
	try
	{
		map.graph.find_next_vehicle_suspension(&iterator);
		assert(false);
	}
	catch (std::runtime_error const &) {}
	assert(iterator.index == NONE);
	map.graph.contents.suspensions.count--;
	assert(map.graph.find_next_vehicle_suspension(&iterator));
}
""",
        ))
        run_probe(source, includes=[Path(__file__).resolve().parents[1] / "include"])
