"""Exercise TU geometry reconstruction with in-memory tags and a recording vertex buffer."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


def geometry_source():
    geometry = "geometry/geometry_block.cpp"
    cache = "cache/cache_files.cpp"
    pointer = ("static void *geometry_section_get_resource_pointer(geometry_block_info const *block_info, "
               "geometry_block_resource const *resource, long block_data_size, byte const *block_data)")
    return "\n".join((
        r"""
#include <assert.h>
#include <stddef.h>
#include <stdexcept>
#define NONE (-1)
#define OPENH2_NATIVE
#define match_assert(...) ((void)0)
#define match_vassert(...) ((void)0)
#define match_unreachable(...) assert(false)
#define STRUCTURE_BSP_TAG 1
#define STRUCTURE_LIGHTMAP_TAG 2
typedef unsigned char byte;
typedef unsigned short word;
template<typename T, typename S, long N> struct c_flags { S flags; };
enum e_geometry_block_info_bit { k_number_of_geometry_block_info_bits };
#include "../include/xbox/vertex_buffer.h"
static bool pointer_is_aligned(void *p, long bits) { return !((unsigned long)p & ((1UL << bits) - 1)); }
""",
        section("cseries/cseries.h", "#define LONG_BITS ", "\n"),
        section("cseries/cseries.h", "#define UNSIGNED_SHORT_MAX ", "\n"),
        section("tag_files/tag_groups.h", "struct tag_block\n", "\n};"),
        section("tag_files/tag_groups.h", "struct tag_data\n", "\n};"),
        section("tag_files/tag_groups.h", "#ifdef DEBUG\n#define TAG_BLOCK_GET_ELEMENT", "\n#endif"),
        section("memory/static_arrays.h", "template<typename t_type, typename t_storage_type, long k_minimum_value, "
                "long k_maximum_value_plus_one>\nclass c_enum\n", "\n};"),
        section("cache/cache_files.h", "struct cache_file_tag_instance\n", "\n};"),
        section(cache, "struct s_cache_file_structure_bsp_header\n", "\n};"),
        section("cache/geometry_cache.h", "struct geometry_block_info\n", "\n};"),
        section("geometry/geometry_block.h", "enum e_geometry_block_resource_type", "\n};"),
        section("geometry/geometry_block.h", "struct geometry_block_resource\n", "\n};"),
        section("rasterizer/rasterizer_vertex_buffers.h", "struct rasterizer_vertex_buffer\n", "\n};"),
        section(geometry, "#define GEOMETRY_BLOCK_HEADER_SIGNATURE", "/* ---------- prototypes */"),
        r"""
static struct { s_cache_file_structure_bsp_header *structure_bsp_header; } g_cache_file_globals;
static cache_file_tag_instance owner;
static cache_file_tag_instance *cache_file_tag_instance_try_and_get_unsafe(long) { return &owner; }
static long registered;
static void rasterizer_vertex_buffer_register(rasterizer_vertex_buffer *v, void *p, bool)
{
	assert(v->base_address == p);
	assert(v->hardware_format == &v->local_d3d_vertex_buffer);
	registered++;
}
static_assert(offsetof(D3DResource, Common) == 0);
static_assert(offsetof(D3DResource, Data) == 4);
static_assert(offsetof(D3DResource, Lock) == 8);
static_assert(offsetof(rasterizer_vertex_buffer, hardware_format) == 16);
static_assert(offsetof(rasterizer_vertex_buffer, local_d3d_vertex_buffer) == 20);
static_assert(sizeof(rasterizer_vertex_buffer) == 32);
""",
        section(cache, "bool cache_file_tag_contains("),
        section(geometry, "bool geometry_block_info_valid("),
        section(geometry, pointer + "\n{"),
        section(geometry, "static bool geometry_section_owner_valid("),
        section(geometry, "static bool geometry_section_resources_valid("),
        section(geometry, "bool geometry_section_verify_block("),
        section(geometry, "void geometry_section_reconstruct_from_block("),
        section(geometry, "void geometry_section_release_block("),
    ))


class TUGeometryBlock(unittest.TestCase):
    def test_reconstruction(self):
        run_probe(geometry_source() + r"""
int main()
{
	struct
	{
		s_cache_file_structure_bsp_header header;
		tag_block section;
		geometry_block_info info;
		geometry_block_resource resources[2];
	} tag = {};
	struct block
	{
		geometry_block_header header;
		tag_block buffers;
		geometry_block_resource_header first;
		rasterizer_vertex_buffer buffer;
		geometry_block_resource_header second;
		byte vertices[16];
		geometry_block_footer footer;
	};
	alignas(64) block data = {};
	auto &info = tag.info;
	owner = {3, 7, &tag.section, sizeof(tag) - sizeof(tag.header)};
	info.owner_tag_index = owner.tag_index;
	info.owner_tag_section_offset = -(long)sizeof(tag_block);
	info.section_data_size = sizeof(tag_block);
	info.resource_data_size = sizeof(data) - sizeof(data.header) - sizeof(data.buffers) - sizeof(data.footer);
	info.geometry_block_size = sizeof(data);
	info.resources = {2, tag.resources};
	data.header = {GEOMETRY_BLOCK_HEADER_SIGNATURE, info.resource_data_size};
	data.footer.signature = GEOMETRY_BLOCK_FOOTER_SIGNATURE;
	data.first.signature = data.second.signature = GEOMETRY_BLOCK_RESOURCE_SIGNATURE;
	data.buffer.stride = 4;
	auto &first = tag.resources[0];
	first.type = _geometry_block_resource_tag_block;
	first.secondary_locator = sizeof(data.buffer);
	first.resource_data_size = sizeof(data.buffer);
	first.resource_data_offset = sizeof(data.first);
	auto &second = tag.resources[1];
	second.type = _geometry_block_resource_vertex_buffer;
	second.resource_data_size = sizeof(data.vertices);
	second.resource_data_offset = offsetof(block, vertices) - offsetof(block, first);
	auto bytes = (byte *)&data;
	auto load = [&] { geometry_section_reconstruct_from_block(&info, sizeof(data), bytes); };
	auto reject = [&]
	{
		try { load(); assert(false); }
		catch (std::runtime_error const &) { assert(!tag.section.address && !data.buffers.address && !registered); }
	};
	assert(!geometry_section_verify_block(&info, sizeof(data) - 1, bytes));
	owner.tag_index++;
	reject();
	owner.tag_index--;
	data.first.signature = 0;
	reject();
	data.first.signature = GEOMETRY_BLOCK_RESOURCE_SIGNATURE;
	info.resources.count++;
	reject();
	info.resources.count--;
	first.primary_locator++;
	reject();
	first.primary_locator--;
	second.secondary_locator++;
	reject();
	second.secondary_locator--;
	second.resource_data_size++;
	reject();
	second.resource_data_size--;
	data.buffer.stride = 0;
	reject();
	data.buffer.stride = 4;
	load();
	assert(registered == 1 && data.buffer.count == 4 && tag.section.address == &data.buffers);
	try { load(); assert(false); }
	catch (std::runtime_error const &) { assert(registered == 1 && tag.section.address == &data.buffers); }
	geometry_section_release_block(&info, sizeof(data), bytes);
	assert(!tag.section.address && !tag.section.count);

	owner.group_tag = STRUCTURE_BSP_TAG;
	owner.size = 0;
	assert(!geometry_section_verify_block(&info, sizeof(data), bytes));
	tag.header = {sizeof(tag), &tag.section, nullptr, 0};
	g_cache_file_globals.structure_bsp_header = &tag.header;
	tag.header.total_size--;
	assert(!geometry_section_verify_block(&info, sizeof(data), bytes));
	tag.header.total_size++;
	load();
	assert(registered == 2 && data.buffer.count == 4);
}
""")
