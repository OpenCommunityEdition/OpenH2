"""Check TU model widget scene lists in isolated tag storage."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


class TUModelWidget(unittest.TestCase):
    def test_scenes(self):
        model = "interface/user_interface_model_block.cpp"
        source = "\n".join((
            r"""
#include <assert.h>
#include <stdexcept>
#include <string.h>
typedef unsigned char byte;
typedef float real;
struct real_vector3d { real v[3]; };
typedef real_vector3d real_point3d;
struct rectangle2d { short v[4]; };
""",
            section("tag_files/tag_groups.h", "struct tag_block\n", "\n};"),
            section("tag_files/tag_groups.h", "#ifdef DEBUG\n#define TAG_BLOCK_GET_ELEMENT", "\n#endif"),
            section("interface/user_interface_model_block.h", "struct s_ui_model_scene_reference\n", "\n};"),
            section(model, "enum\n{\n\tk_maximum_model_scene_objects", "char name[32];\n};"),
            r"""
struct c_model_widget { static void check_model_scenes(tag_block const &); };
static struct
{
	s_ui_model_scene_reference scenes[2];
	s_ui_model_scene_name_reference objects[k_maximum_model_scene_objects + 1];
	s_ui_model_scene_name_reference lights[k_maximum_model_scene_lights + 1];
} map;
struct s_cache_file_header { long total_tags_size, tag_data_size; };
static s_cache_file_header header = {sizeof(map), sizeof(map)};
static auto *cache_files_get_header() { return &header; }
static auto *cache_file_globals_get_tags_header() { return &map; }
#include "cache/cache_file_tag_blocks.h"
""",
            section(model, "static bool model_scene_names_valid("),
            section(model, "void c_model_widget::check_model_scenes("),
            r"""
int main()
{
	tag_block scenes = {2, map.scenes};
	auto check = [&] {
		try { c_model_widget::check_model_scenes(scenes); }
		catch (std::runtime_error const &) { return false; }
		return true;
	};
	auto &scene = map.scenes[1];
	assert(check());
	scene.objects = {k_maximum_model_scene_objects, map.objects};
	scene.lights = {k_maximum_model_scene_lights, map.lights};
	assert(check());
	scene.objects.count++;
	assert(!check());
	scene.objects.count--;
	scene.lights.count++;
	assert(!check());
	scene.lights.count--;
	auto &last = map.lights[k_maximum_model_scene_lights - 1].name;
	memset(last, 'a', sizeof(last));
	assert(!check());
	last[sizeof(last) - 1] = 0;
	assert(check());
	scenes.address = NULL;
	assert(!check());
	scenes.count = 0;
	assert(check());
}
""",
        ))
        run_probe(source, includes=[Path(__file__).resolve().parents[1] / "include"])
