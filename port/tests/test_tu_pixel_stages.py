"""Exercise TU pixel shader assembly without a graphics device."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


class TUShader(unittest.TestCase):
    def test_pixel_stages(self):
        shader = "shaders/shader_definitions.h"
        submit = "rasterizer/xbox/rasterizer_xbox_shader_submit_new.cpp"
        run_probe("\n".join((
            r"""
#include <assert.h>
#include <stdexcept>
#include <string.h>
#define csmemset memset
#define csmemcpy memcpy
#define OPENH2_NATIVE
#define NONE (-1)
#define NUMBEROF(a) (sizeof(a) / sizeof((a)[0]))
#define TEST_FLAG(a, b) ((a) & (1UL << (b)))
#define SET_FLAG(a, b, c) ((a) |= 1UL << (b))
#define SET_MASKED_BITS(a, b, c) ((a) = ((a) & ~(b)) | ((c) & (b)))
#define match_assert(file, line, expression) assert(expression)
#define PS_COMBINERINPUTS(...) 0
#define PS_COMBINERCOUNT(count, flags) (count)
#define FLOOR(x, y) ((x) > (y) ? (x) : (y))
typedef unsigned char byte;
typedef unsigned short word;
struct s_cache_file_header { long total_tags_size, tag_data_size; };
static s_cache_file_header header;
static auto *cache_files_get_header() { return &header; }
static void *cache_file_globals_get_tags_header();
""",
            section("tag_files/tag_groups.h", "struct tag_block\n", "\n};"),
            f'#include "{(Path(__file__).resolve().parents[1] / "include/cache/cache_file_tag_blocks.h").as_posix()}"',
            section(submit, "enum\n{\n\t/* The combiner index", "\n};"),
            section(submit, "enum\n{\n\t_pixel_shader_permutation_has_final_combiner_bit", "\n};"),
            section("shaders/shader_postprocess_definitions.h", "enum\n{\n\tk_shader_value_extern_count", "\n};"),
            section(shader, "struct s_tag_block_index\n", "\n};"),
            "#pragma pack(push, 2)",
            section(shader, "struct s_shader_pass_postprocess_implementation_new\n", "\n};"),
            "#pragma pack(pop)",
            section(shader, "struct s_shader_template_postprocess_remapping_new\n", "\n};"),
            section(shader, "struct s_render_state\n", "\n};"),
            section(shader, "struct s_shader_pass_postprocess_texture_new\n", "tag_block old_implementations;\n};"),
            r"""
struct D3DPIXELSHADERDEF
{
	unsigned long PSTextureModes, PSInputTexture, PSDotMapping, PSCombinerCount;
	unsigned long PSRGBInputs[8], PSRGBOutputs[8], PSAlphaInputs[8], PSAlphaOutputs[8];
	unsigned long PSConstant0[8], PSConstant1[8];
	unsigned long PSFinalCombinerInputsABCD, PSFinalCombinerInputsEFG;
	unsigned long PSFinalCombinerConstant0, PSFinalCombinerConstant1;
};
static struct
{
	s_pixel_shader_fragment fragments[2];
	s_pixel_shader_permutation_new permutations[3];
	s_pixel_shader_combiner combiners[9];
	s_render_state states[1];
} tags;
static void *cache_file_globals_get_tags_header() { return &tags; }
static unsigned long component_masks[] = {~0UL};
struct constants
{
	unsigned long color;
	s_shader_template_postprocess_remapping_new remap;
	auto *get_pixel_constant(long) { return &color; }
	auto *get_remapping(long) { return &remap; }
};
static float const k_maximum_mipmap_lod = 2.0f;
static long restored;
struct c_shader_submission_interface_new
{
	s_shader_pass_postprocess_definition_new *m_shader_pass_definition;
	s_shader_pass_postprocess_implementation_new *m_shader_pass_implementation;
	constants *m_shader_definition, *m_template_definition;
	long m_switch_externs[k_shader_switch_extern_count];
	D3DPIXELSHADERDEF m_pixel_shader;
	unsigned long m_dirty_pixel_constants[2];
	char m_fragment_first_stages[16];
	long m_shader_index;
	void *m_template_level_of_detail, *m_template_pass, *m_template_implementation;
	unsigned long m_dirty_switch_externs[1];
	struct { long bitmap_group_index; float mipmap_lod; } m_textures[1];
	void reset();
	void submit_render_states(s_tag_block_index const &states)
	{
		assert(states.start_index == 0 && states.count == 1);
		restored++;
	}
	void build_pixel_shader();
	void submit(long, long, long, long, long, float);
	void submit_pixel_constants(s_tag_block_index const &);
};
""",
            section(submit, "static void copy_pixel_shader("),
            "void c_shader_submission_interface_new::submit(long, long, long, long, long, float) {",
            section(submit, "\t\tif (m_shader_pass_implementation->ps_fragments.count == 0)",
                    "\n\t\t\tbuild_pixel_shader();\n\t\t}"),
            "}",
            section(submit, "inline void c_shader_submission_interface_new::reset()"),
            section(submit, "static void check_pixel_shader("),
            section(submit, "static void check_pixel_constant_stage("),
            section(submit, "void c_shader_submission_interface_new::build_pixel_shader("),
            section(submit, "void c_shader_submission_interface_new::submit_pixel_constants("),
            r"""
static c_shader_submission_interface_new g_shader_submit_interface;
static bool shader_submit_initialize_pending;
static long exits;
#define profile_exit(...) (++exits)
static void submit(long shader_index, long level_of_detail, long layer_index, long pass_index, long implementation_index, float lod_screen_pixels)
{
""",
            section(submit, "/* port: a rejected submission", "\n#else").split("#else")[0],
            r"""
}

int main()
{
	header.total_tags_size = header.tag_data_size = sizeof(tags);
	s_shader_pass_postprocess_definition_new pass = {};
	pass.ps_fragments = {2, tags.fragments};
	pass.ps_permutations = {3, tags.permutations};
	pass.ps_combiners = {9, tags.combiners};
	s_shader_pass_postprocess_implementation_new impl = {};
	D3DPIXELSHADERDEF shader = {};
	shader.PSTextureModes = 11;
	shader.PSInputTexture = 22;
	shader.PSDotMapping = 33;
	shader.PSFinalCombinerConstant1 = 44;
	memcpy(impl.pixel_shader, &shader, sizeof(shader));
	impl.ps_fragments = {0, 2};
	tags.fragments[0] = {NONE, {0, 1}};
	tags.fragments[1] = {0, {1, 2}};
	tags.permutations[0].combiners = {0, 7};
	tags.permutations[2] = {1, 1, {7, 2}};
	tags.combiners[8].constant0 = 42;
	constants values = {};
	values.color = 17;
	c_shader_submission_interface_new view = {&pass, &impl, &values, &values};
	view.build_pixel_shader();
	assert(view.m_pixel_shader.PSTextureModes == 11 && view.m_pixel_shader.PSInputTexture == 22);
	assert(view.m_pixel_shader.PSDotMapping == 33 && view.m_pixel_shader.PSCombinerCount == 7);
	assert(view.m_pixel_shader.PSFinalCombinerConstant1 == 0);
	view.m_switch_externs[0] = 1;
	view.build_pixel_shader();
	assert(view.m_pixel_shader.PSCombinerCount == 8 && view.m_pixel_shader.PSFinalCombinerConstant0 == 42);
	auto &mapping = values.remap.pixel_constant;
	mapping.fragment_index = mapping.permutation_index = 1;
	view.submit_pixel_constants({0, 1});
	assert(view.m_pixel_shader.PSConstant0[7] == 17);
	mapping.combiner_stage_index = k_final_combiner_index;
	view.submit_pixel_constants({0, 1});
	assert(view.m_pixel_shader.PSFinalCombinerConstant0 == 17);
	mapping.combiner_stage_index = 1;
	try { view.submit_pixel_constants({0, 1}); assert(false); } catch (std::runtime_error const &) {}
	tags.permutations[2].flags = 0;
	try { view.build_pixel_shader(); assert(false); } catch (std::runtime_error const &) {}
	assert(view.m_pixel_shader.PSConstant0[7] == 17);
	view.m_switch_externs[0] = 2;
	try { view.build_pixel_shader(); assert(false); } catch (std::runtime_error const &) {}
	pass.render_states = {1, tags.states};
	impl.default_render_states = {0, 1};
	g_shader_submit_interface = view;
	try { submit(0, 0, 0, 0, 0, 0); assert(false); } catch (std::runtime_error const &) {}
	assert(shader_submit_initialize_pending && exits == 1 && !g_shader_submit_interface.m_shader_pass_implementation);
	auto &gpu = g_shader_submit_interface;
	assert(restored == 1 && gpu.m_shader_index == NONE && gpu.m_dirty_switch_externs[0] == ~0UL);
	assert(gpu.m_switch_externs[0] == 2);
	gpu.m_shader_pass_definition = &pass;
	gpu.m_shader_pass_implementation = &impl;
	gpu.m_switch_externs[0] = 0;
	submit(0, 0, 0, 0, 0, 0);
	assert(gpu.m_pixel_shader.PSCombinerCount == 7);
	impl.default_render_states.count++;
	gpu.reset();
	assert(restored == 1 && !gpu.m_shader_pass_implementation);
	impl.ps_fragments.count = 0;
	view.submit(0, 0, 0, 0, 0, 0);
	assert(!memcmp(&view.m_pixel_shader, &shader, sizeof(shader)));
	mapping.combiner_stage_index = 0;
	view.submit_pixel_constants({0, 1});
	assert(view.m_pixel_shader.PSConstant0[0] == 17);
}
""",
        )))
