"""Check native TU vertex declarations without a graphics device."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


class TUVertex(unittest.TestCase):
    def test_declarations(self):
        submit = "rasterizer/xbox/rasterizer_xbox_submit.cpp"
        shader = "rasterizer/rasterizer_vertex_shader_definitions.h"
        vertex = "rasterizer/rasterizer_vertex_definitions.h"
        run_probe("\n".join((
            r"""
#include <assert.h>
#include <stdexcept>
#include <string.h>
#define OPENH2_NATIVE
#define NONE (-1)
#define NUMBEROF(a) (sizeof(a) / sizeof((a)[0]))
#define match_assert(...) ((void)0)
#define match_unreachable(...) assert(false)
#define TAG_BLOCK_GET_ELEMENT(b, i, t) ((t *)(b)->address + (i))
#define DATUM_INDEX_TO_ABSOLUTE_INDEX(i) (i)
#define SET_FLAG(mask, bit, value) ((mask) |= 1UL << (bit))
#define csmemset memset
typedef unsigned char byte;
typedef unsigned short word;
""",
            section("tag_files/tag_groups.h", "struct tag_block\n", "\n};"),
            section("tag_files/tag_groups.h", "struct tag_data\n", "\n};"),
            section(vertex, "enum e_vertex_element_type\n", "\n};"),
            section(vertex, "enum e_rasterizer_vertex_attribute\n", "\n};"),
            section(vertex, "enum\n{\n\tMAXIMUM_REGISTER_MAPPINGS", "\n};"),
            section(vertex, "struct rasterizer_vertex_register_mapping\n", "\n};"),
            section(vertex, "struct rasterizer_vertex_declaration\n", "\n};"),
            section(submit, "enum\n{\n\tk_maximum_uploaded_shader_blocks", "\n};"),
            section(submit, "struct s_uploaded_shader_block\n", "\n};"),
            r"""
struct D3DVertexBuffer {};
struct D3DSTREAM_INPUT { D3DVertexBuffer *VertexBuffer; unsigned long Stride, Offset; };
struct D3DVERTEXSHADERINPUT { long StreamIndex, Offset, Format, TessType, TessSource; };
struct D3DVERTEXATTRIBUTEFORMAT { D3DVERTEXSHADERINPUT Input[k_maximum_vertex_streams]; };
enum { D3DVSDT_NONE = -1 };
static long rasterizer_get_hardware_vertex_format(long format) { return format; }
static long rasterizer_vertex_get_stride_from_format(long) { return 4; }
static struct { long size; } global_tag_instances[1];
static void *tag_get(long, long);
static struct s_cache_file_header { long total_tags_size, tag_data_size; } header;
static auto *cache_files_get_header() { return &header; }
static void *cache_file_globals_get_tags_header();
""",
            f'#include "{(Path(__file__).resolve().parents[1] / "include/cache/cache_file_tag_blocks.h").as_posix()}"',
            section(shader, "#define VERTEX_SHADER_DEFINITION_TAG ", "\n"),
            section(shader, "class c_vertex_shader_classification\n", "\n};"),
            section(shader, "class c_vertex_shader_definition\n", "\n};"),
            r"""
static struct
{
	c_vertex_shader_definition definition;
	c_vertex_shader_classification classification;
	word registers[k_maximum_vertex_streams];
} tags;
static void *tag_get(long, long) { return &tags.definition; }
static void *cache_file_globals_get_tags_header() { return &tags; }
struct c_gpu_frontend
{
	void build_declarations(D3DVERTEXATTRIBUTEFORMAT *);
	void set_shader_input_declaration(rasterizer_vertex_declaration const *, long);
	void set_stream(D3DVertexBuffer *, unsigned long, unsigned long, long);
	void set_stream_and_declaration(D3DVertexBuffer *, unsigned long, unsigned long, rasterizer_vertex_declaration const *);
""",
            section(submit, "\ts_uploaded_shader_block m_uploaded_shaders_blocks[", "\n};"),
            section(submit, "inline void c_gpu_frontend::set_stream(\n"),
            section(submit, "inline void c_gpu_frontend::set_shader_input_declaration(\n"),
            section(submit, "inline void c_gpu_frontend::set_stream_and_declaration(\n"),
            section(submit, "inline unsigned long get_vertex_shader_attributes(\n"),
            section(submit, "inline void c_gpu_frontend::build_declarations(\n"),
            r"""
int main()
{
	header = {sizeof(tags), sizeof(tags)};
	global_tag_instances[0].size = sizeof(tags.definition);
	tag_block classes = {1, &tags.classification};
	tag_block registers = {k_maximum_vertex_streams, tags.registers};
	memcpy((byte *)&tags.definition + 4, &classes, sizeof(classes));
	auto set_registers = [&]() { memcpy((byte *)&tags.classification + 4, &registers, sizeof(registers)); };
	set_registers();
	auto reject = [](auto call) {
		try { call(); assert(false); }
		catch (std::runtime_error const &) {}
	};
	c_gpu_frontend gpu = {};
	D3DVERTEXATTRIBUTEFORMAT format;
	rasterizer_vertex_declaration declaration = {};
	declaration.register_mappings[0].attribute = _rasterizer_vertex_attribute_color;
	declaration.register_mappings[1].attribute = _rasterizer_vertex_attribute_terminator;
	reject([&]() { gpu.set_shader_input_declaration(&declaration, -1); });
	reject([&]() { get_vertex_shader_attributes(0, 1); });
	registers.count++;
	set_registers();
	reject([&]() { get_vertex_shader_attributes(0, 0); });
	registers.count--;
	set_registers();
	auto &last = tags.registers[k_maximum_vertex_streams - 1];
	last = NUMBER_OF_RASTERIZER_VERTEX_ATTRIBUTES;
	reject([&]() { get_vertex_shader_attributes(0, 0); });
	last = _rasterizer_vertex_attribute_color;
	assert(get_vertex_shader_attributes(0, 0) == (1UL | (1UL << last)));
	gpu.set_shader_input_declaration(&declaration, 0);
	declaration.register_mappings[0].attribute = NUMBER_OF_RASTERIZER_VERTEX_ATTRIBUTES;
	reject([&]() { gpu.build_declarations(&format); });
	declaration.register_mappings[0].attribute = _rasterizer_vertex_attribute_color;
	declaration.register_mappings[0].format = k_number_of_vertex_element_types;
	reject([&]() { gpu.build_declarations(&format); });
	declaration.register_mappings[0].format = _vertex_element_type_float1;
	gpu.build_declarations(&format);
	assert(format.Input[k_maximum_vertex_streams - 1].Format == _vertex_element_type_float1);
	rasterizer_vertex_declaration first = declaration, second = declaration;
	first.register_mappings[0].attribute = _rasterizer_vertex_attribute_position;
	second.register_mappings[0].format = k_number_of_vertex_element_types;
	gpu.set_shader_input_declaration(&first, 0);
	gpu.set_shader_input_declaration(&second, 1);
	gpu.m_submitted_stream_count = 2;
	auto previous = format;
	reject([&]() { gpu.build_declarations(&format); });
	assert(!memcmp(&previous, &format, sizeof(format)) && gpu.m_declarations_dirty);
	assert(gpu.m_shader_input_declarations[0] == &first && gpu.m_shader_input_declarations[1] == &second);
	assert(gpu.m_submitted_declarations[0] == &declaration && !gpu.m_submitted_declarations[1]);
	second.register_mappings[0].format = _vertex_element_type_float1;
	gpu.build_declarations(&format);
	assert(format.Input[k_maximum_vertex_streams - 1].StreamIndex == 1);
	assert(gpu.m_submitted_declarations[0] == &first && gpu.m_submitted_declarations[1] == &second);
	assert(!gpu.m_shader_input_declarations[0] && !gpu.m_shader_input_declarations[1] && !gpu.m_declarations_dirty);
	gpu.m_submitted_stream_count = k_maximum_vertex_streams;
	reject([&]() { gpu.set_stream_and_declaration(nullptr, 1, 0, &declaration); });
	assert(gpu.m_submitted_stream_count == k_maximum_vertex_streams);
}
""",
        )))
