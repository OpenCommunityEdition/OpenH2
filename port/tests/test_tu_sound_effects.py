"""Check the TU sound effect builder with an isolated speaker writer."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


class TUSoundEffects(unittest.TestCase):
    def test_effect_storage(self):
        sound = "sound/platform_sound_effect_postprocess_xbox.cpp"
        types = "sound/platform_sound_effect_definitions.h"
        source = "\n".join((
            r"""
#include <assert.h>
#include <stddef.h>
#define OPENH2_NATIVE
#define FLAG(bit) (1UL << (bit))
#define NONE (-1)
#include "tu_probe_assert.h"
#define TEST_BIT(value, bit) ((value) & (1UL << (bit)))
typedef unsigned char byte;
typedef unsigned long dword;
typedef float real;
typedef long string_id;
""",
            section(types, "enum _DSFX_EFFECT_TYPE : int", ";"),
            section("cseries/cseries.h", "#define ENUM_PREFIX_INCREMENT(", "\n\n"),
            section("cseries/cseries.h", "inline unsigned long align_up(unsigned long value, long alignment_bits)\n{"),
            section("tag_files/tag_groups.h", "struct tag_block\n", "\n};"),
            section("tag_files/tag_groups.h", "#ifdef DEBUG\n#define TAG_BLOCK_GET_ELEMENT", "\n#endif"),
            section(types, "enum\n{\n\tk_maximum_platform_dsp_effect_dwords", "\n};"),
            section(types, "enum e_platform_sound_effect_component_type\n", "k_number_of_platform_sound_effect_speakers\n};"),
            section(types, "struct s_platform_sound_effect_header\n", "string_id input_dsp_effect_name;\n};"),
            section("sound/platform_sound_effect_postprocess_xbox.h", "class c_platform_sound_dsp_effect_iterator\n", "\n};"),
            section(sound, "c_platform_sound_dsp_effect_iterator::c_platform_sound_dsp_effect_iterator("),
            section(sound, "s_platform_sound_effect_data *c_platform_sound_dsp_effect_iterator::get_sound_effect_data("),
            section(sound, "unsigned long c_platform_sound_dsp_effect_iterator::get_sound_effect_size("),
            section(sound, "void c_platform_sound_dsp_effect_iterator::next("),
            r"""
static_assert(sizeof(s_dsound_effect_high_level_definition) == 0x34);
static_assert(offsetof(s_dsound_effect_high_level_definition, parameters) == 4);
inline ENUM_PREFIX_INCREMENT(e_platform_sound_effect_speaker_type)
static struct
{
	s_platform_sound_effect_template effects[k_maximum_platform_sound_effects];
	s_platform_sound_effect_component components[k_maximum_platform_sound_effect_components];
} map;
struct s_cache_file_header { long total_tags_size, tag_data_size; };
static s_cache_file_header header = {sizeof(map), sizeof(map)};
static auto *cache_files_get_header() { return &header; }
static auto *cache_file_globals_get_tags_header() { return &map; }
#include "cache/cache_file_tag_blocks.h"
struct s_platform_sound_effect_definition {};
struct s_platform_sound_effect_input_parameters {};
struct s_platform_sound_effect_collection
{
	tag_block sound_effects;
	struct { bool test(long) const { return false; } long get_unsafe() const { return 0; } } sound_effect_overrides;
};
static long count_bits(long) { return 0; }
static bool platform_sound_effect_supports_3d_positioning(string_id name) { return name == 1; }
static long writes;
static void platform_sound_effect_dump_effect_data(s_platform_sound_effect_template const *effect,
	s_platform_sound_effect_definition const *, s_platform_sound_effect_input_parameters const *,
	e_platform_sound_effect_speaker_type, s_platform_sound_effect_data *out)
{
	++writes;
	out->header = effect->effect_header;
}
""",
            section(sound, "static bool platform_sound_effect_storage_fits("),
            section(sound, "void platform_sound_effect_build_effect("),
            r"""
int main()
{
	s_platform_sound_effect_collection collection = {};
	s_platform_sound_effect_template_collection templates = {{1, map.effects}};
	s_platform_sound_effect_hardware_format_storage storage = {};
	s_platform_sound_effect_input_parameters inputs = {};
	long size;
	auto submit = [&]() {
		writes = 0;
		size = -1;
		platform_sound_effect_build_effect(&collection, &templates, &inputs, &storage, &size);
		return size;
	};
	auto reject = [&]() {
		assert(!submit() && !writes && !storage.dsp_effect_header.effect_count);
	};
	auto &effect = map.effects[0];
	effect.components = {k_maximum_high_level_effect_parameters, map.components};
	effect.effect_header.flags = 1 << _platform_sound_effect_high_level_bit;
	effect.effect_header.effect_size = sizeof(s_dsound_effect_high_level_definition);
	assert(submit() == 68 && writes == 1);
	effect.components.count++;
	reject();
	effect.components.count--;
	effect.effect_header.effect_size -= sizeof(dword);
	reject();
	effect.effect_header.flags = 0;
	effect.components.count = 2;
	effect.effect_header.effect_size = 2 * sizeof(dword);
	effect.dsp_effect_name = 1;
	assert(submit() == 84 && writes == k_number_of_platform_sound_effect_speakers);
	templates.effect_templates.count = 2;
	map.effects[1].effect_header.effect_size = sizeof(storage) - size - sizeof(s_platform_sound_effect_header);
	assert(submit() == sizeof(storage));
	map.effects[1].effect_header.effect_size += sizeof(dword);
	reject();
	templates.effect_templates.count = k_maximum_platform_sound_effects + 1;
	reject();
	templates.effect_templates.count = 1;
	assert(submit() == 84);
}
""",
        ))
        run_probe(source, includes=[Path(__file__).resolve().parents[1] / "include"])
