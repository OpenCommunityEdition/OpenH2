"""Check TU model lighting and decorator selection without a graphics device."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


class TURenderSelection(unittest.TestCase):
    def test_selection(self):
        source = "\n".join((
            r"""
#include <assert.h>
#include <stdexcept>
#define OPENH2_NATIVE
""",
            section("render/render_prt.h", "enum\n{\n\tk_pca_weights_per_vertex", "\n};"),
            section("tag_files/tag_groups.h", "struct tag_block\n", "\n};"),
            section("tag_files/tag_groups.h", "#ifdef DEBUG\n#define TAG_BLOCK_GET_ELEMENT", "\n#endif"),
            section("decorators/decorator_definitions.h", "enum e_decorator_type", "\n};"),
            r"""
struct prt_info { short m_sh_order; };
struct render_model_definition { tag_block prt_info; };
static prt_info lighting;
struct s_cache_file_header { long total_tags_size, tag_data_size; };
static s_cache_file_header header = {sizeof(lighting), sizeof(lighting)};
static auto *cache_files_get_header() { return &header; }
static void *cache_file_globals_get_tags_header() { return &lighting; }
#include "cache/cache_file_tag_blocks.h"
""",
            section("render/render_lod_new.cpp", "static prt_info *render_model_prt_info_get("),
            r"""
struct c_decorator_class_definition
{
	unsigned char type;
	unsigned char get_type() const { return type; }
};
struct test_set
{
	c_decorator_class_definition classes[3];
	auto const &get_class(long i) { return classes[i]; }
};

int main()
{
	render_model_definition model = {};
	auto reject = [&]
	{
		try { render_model_prt_info_get(&model); assert(false); }
		catch (std::runtime_error const &) {}
	};
	reject();
	model.prt_info = {2, &lighting};
	lighting.m_sh_order = k_prt_sh_order;
	reject();
	model.prt_info.count--;
	lighting.m_sh_order--;
	reject();
	lighting.m_sh_order += 2;
	reject();
	lighting.m_sh_order = k_prt_sh_order;
	assert(render_model_prt_info_get(&model) == &lighting);

	test_set set = {{{k_number_of_decorator_types}, {255}, {k_number_of_decorator_types - 1}}};
	auto *decorator_set = &set;
	long submitted = 0;
	for (long i = 0; i < 3; i++)
	{
		struct { long class_index; } decorator_group = {i};
""",
            section("render/render_submit.cpp",
                    "c_decorator_class_definition const &decorator_class = decorator_set->get_class(decorator_group.class_index);",
                    "\n#endif"),
            r"""
		assert(decorator_class.get_type() == k_number_of_decorator_types - 1);
		submitted++;
	}
	assert(submitted == 1);
}
""",
        ))
        run_probe(source, includes=[Path(__file__).resolve().parents[1] / "include"])
