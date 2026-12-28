"""Check TU bitmap mappings without submitting to a graphics device."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


class TURemapping(unittest.TestCase):
    def test_bitmap_state(self):
        shader = "shaders/shader_definitions.h"
        submit = "rasterizer/xbox/rasterizer_xbox_shader_submit_new.cpp"
        run_probe("\n".join((
            r"""
#include <assert.h>
#include <stdexcept>
#define OPENH2_NATIVE
#define NONE (-1)
#define NUMBEROF(a) (sizeof(a) / sizeof((a)[0]))
#define TAG_BLOCK_GET_ELEMENT(block, i, t) ((t *)(block)->address + (i))
typedef unsigned char byte;
typedef unsigned short word;
typedef long string_id;
typedef float real;
struct real_vector3d { real i, j, k; };
struct real_vector4d { real i, j, k, l; };
typedef real_vector3d real_rgb_color;
typedef long e_shader_bitmap_property;
typedef long e_shader_color_property;
typedef long e_shader_value_property;
struct s_cache_file_header { long total_tags_size, tag_data_size; };
static s_cache_file_header header;
static auto *cache_files_get_header() { return &header; }
static void *cache_file_globals_get_tags_header();
""",
            section("tag_files/tag_groups.h", "struct tag_block\n", "\n};"),
            section("tag_files/tag_groups.h", "struct tag_data\n", "\n};"),
            section("tag_files/tag_groups.h", "struct tag_reference\n", "\n};"),
            f'#include "{(Path(__file__).resolve().parents[1] / "include/cache/cache_file_tag_blocks.h").as_posix()}"',
            r"""
struct c_function_definition
{
	tag_data data;
	real map_to_output_range(real value) const { return value; }
};
static real evaluate_base_overlay(const c_function_definition *, long, long, real) { return 12; }
static struct { struct { long index; } default_textures[1]; } defaults;
static auto *global_rasterizer_data = &defaults;
enum { _bitmap_type_2d, k_maximum_mipmap_lod };
""",
            section(shader, "struct s_tag_block_index\n", "\n};"),
            "#pragma pack(push, 2)",
            section(shader, "struct s_shader_template_postprocess_level_of_detail_new\n", "tag_block old_levels_of_detail;\n};"),
            section(submit, "struct s_shader_bitmap_state\n", "\n};"),
            r"""
static struct
{
	s_shader_template_postprocess_remapping_new bindings[2];
	s_shader_postprocess_bitmap_new bitmap;
	s_shader_postprocess_animated_parameter_reference reference;
	s_shader_postprocess_animated_parameter parameter;
	s_shader_postprocess_overlay_reference target;
	s_shader_postprocess_overlay_new overlay;
	s_shader_pass_postprocess_texture_new texture;
} tags;
static void *cache_file_globals_get_tags_header() { return &tags; }
struct c_shader_submission_interface_new
{
	s_shader_postprocess_definition_new *m_shader_definition;
	s_shader_template_postprocess_definition_new *m_template_definition;
	s_shader_pass_postprocess_definition_new *m_shader_pass_definition;
	s_shader_bitmap_state m_bitmaps[64], m_textures[4];
	void submit_bitmaps(s_tag_block_index const &);
	void submit_volatile_bitmaps(s_tag_block_index const &);
	void submit_textures(s_tag_block_index const &);
};
""",
            section(submit, "void c_shader_submission_interface_new::submit_bitmaps("),
            section(submit, "void c_shader_submission_interface_new::submit_volatile_bitmaps("),
            section(submit, "void c_shader_submission_interface_new::submit_textures(", "\n#endif"),
            r"""
}
int main()
{
	header.total_tags_size = header.tag_data_size = sizeof(tags);
	s_shader_postprocess_definition_new shader = {};
	s_shader_template_postprocess_definition_new layout = {};
	s_shader_pass_postprocess_definition_new pass = {};
	c_shader_submission_interface_new view = {&shader, &layout, &pass};
	shader.bitmaps = {1, &tags.bitmap};
	layout.remappings = {2, tags.bindings};
	tags.bitmap.bitmap_group_index = 17;
	tags.bindings[0].bitmap.transform_index = 63;
	tags.bindings[1].bitmap.transform_index = 64;
	try { view.submit_bitmaps({0, 2}); assert(false); } catch (std::runtime_error const &) {}
	assert(!view.m_bitmaps[63].bitmap_group_index);
	view.submit_bitmaps({0, 1});
	assert(view.m_bitmaps[63].bitmap_group_index == 17);
	shader.animated_parameter_references = {1, &tags.reference};
	shader.parameters = {1, &tags.parameter};
	shader.overlay_references = {1, &tags.target};
	shader.overlays = {1, &tags.overlay};
	tags.reference.bitmap.transform_index = 63;
	tags.parameter.overlay_references = {511, 0};
	view.submit_volatile_bitmaps({0, 1});
	assert(!view.m_bitmaps[63].transform[9]);
	tags.parameter.overlay_references = {0, 1};
	tags.target.type = 9;
	view.submit_volatile_bitmaps({0, 1});
	assert(view.m_bitmaps[63].transform[9] == 12);
	tags.target.type++;
	try { view.submit_volatile_bitmaps({0, 1}); assert(false); } catch (std::runtime_error const &) {}
	tags.target.type = 9;
	tags.target.overlay_index = 1;
	try { view.submit_volatile_bitmaps({0, 1}); assert(false); } catch (std::runtime_error const &) {}
	pass.textures = {1, &tags.texture};
	tags.texture.texture_stage_index = 3;
	tags.texture.bitmap_parameter_index = NONE;
	view.submit_textures({0, 1});
	tags.texture.bitmap_parameter_index = 64;
	try { view.submit_textures({0, 1}); assert(false); } catch (std::runtime_error const &) {}
	tags.texture.bitmap_parameter_index = 63;
	tags.texture.texture_stage_index++;
	try { view.submit_textures({0, 1}); assert(false); } catch (std::runtime_error const &) {}
}
""",
        )))
