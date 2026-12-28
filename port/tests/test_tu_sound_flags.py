"""Check TU runtime permutation flags and promotion timers with isolated sound classes."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


class TUSoundFlags(unittest.TestCase):
    def test_permutation_flags(self):
        sound = "sound/sound_cache_file_definitions.cpp"
        header = "sound/sound_cache_file_definitions.h"
        source = "\n".join((
            r"""
#include <assert.h>
#include <stdexcept>
#include <string.h>
#define OPENH2_NATIVE
#define match_assert(file, line, expression) assert(expression)
#define NONE (-1)
#define FLAG(bit) (1UL << (bit))
#define csmemcpy memcpy
typedef unsigned char byte;
typedef float real;
struct s_cache_file_sound_definition { char class_index, promotion_index; };
""",
            section("cseries/cseries.h", "#define CHAR_BITS ", "\n"),
            section("cseries/cseries.h", "#define LONG_BITS ", "\n"),
            section("cseries/cseries.h", "inline unsigned long align_up(unsigned long value, long alignment_bits)\n{"),
            section("tag_files/tag_groups.h", "struct tag_block\n", "\n};"),
            section("tag_files/tag_groups.h", "#ifdef DEBUG\n#define TAG_BLOCK_GET_ELEMENT", "\n#endif"),
            section("tag_files/tag_groups.h", "#ifdef DEBUG\n#define TAG_BLOCK_GET_RANGE", "\n#endif"),
            section(header, "struct s_cache_file_sound_pitch_range\n", "\n};"),
            section("sound/sound_definitions.h", "struct s_sound_promotion_rule\n", "\n};"),
            section("sound/sound_definitions.h", "struct s_sound_promotion_parameters\n", "\n};"),
            section(header, "struct s_sound_cache_file_gestalt_definition\n", "\n};"),
            r"""
struct s_cache_file_header { long total_tags_size, tag_data_size; };
static struct
{
	s_sound_cache_file_gestalt_definition gestalt;
	s_sound_promotion_parameters promotion;
	s_sound_promotion_rule rules[2];
	long timers[2];
	byte flags[5];
} map;
static auto *g_sound_gestalt = &map.gestalt;
static s_cache_file_header header = {sizeof(map), sizeof(map) - sizeof(map.gestalt)};
static s_cache_file_header const *cache_files_get_header() { return &header; }
static void *cache_file_globals_get_tags_header() { return &map; }
#include "cache/cache_file_tag_blocks.h"
struct sound_class_definition
{
	bool deterministic;
	bool is_deterministic() const { return deterministic; }
};
static sound_class_definition sound_class;
static sound_class_definition const *sound_class_get(short) { return &sound_class; }
""",
            section(sound, "s_sound_promotion_parameters *sound_definition_try_and_get_promotion_parameters("),
            section(sound, "long sound_pitch_range_get_permutation_count("),
            section(sound, "static void sound_pitch_range_check_runtime_flags("),
            section(sound, "unsigned long sound_pitch_range_get_runtime_permutation_flags("),
            section(sound, "void sound_pitch_range_set_runtime_permutation_flags("),
            r"""
int main()
{
	s_cache_file_sound_definition sound = {};
	s_cache_file_sound_pitch_range range = {};
	tag_block &flags = map.gestalt.encoded_pitch_range_permutation_flags;
	flags = {sizeof(map.flags), map.flags};
	range.internal_first_flag_index = CHAR_BITS;
	range.permutation_count = LONG_BITS;
	auto read = [&]() { return sound_pitch_range_get_runtime_permutation_flags(&sound, &range); };
	auto write = [&](unsigned long value) { sound_pitch_range_set_runtime_permutation_flags(&sound, &range, value); };
	write(0x12345678);
	assert(read() == 0x12345678 && !map.flags[0]);
	auto reject = [&]()
	{
		try { read(); assert(false); } catch (std::runtime_error const &) {}
		try { write(0); assert(false); } catch (std::runtime_error const &) {}
	};
	range.permutation_count++;
	reject();
	range.permutation_count--;
	flags.count--;
	reject();
	flags.count++;
	range.internal_first_flag_index++;
	reject();
	sound_class.deterministic = true;
	write(0);
	assert(!read());
	sound_class.deterministic = false;
	range.permutation_count = 1;
	write(0);
	assert(!read());
	range.internal_first_flag_index--;
	range.permutation_count = LONG_BITS;
	assert(read() == 0x12345678);
	range.permutation_count = 9;
	write(0x3456);
	assert(read() == 0x3456);

	auto promotion = [&]() { return sound_definition_try_and_get_promotion_parameters(&sound); };
	sound.promotion_index = NONE;
	assert(!promotion());
	map.gestalt.promotions = {1, &map.promotion};
	map.promotion.rules = {2, map.rules};
	map.promotion.runtime_timers = {2, map.timers};
	sound.promotion_index = 0;
	assert(promotion() == &map.promotion);
	map.promotion.runtime_timers.count--;
	try { promotion(); assert(false); } catch (std::runtime_error const &) {}
	map.promotion.runtime_timers.count++;
	sound.promotion_index++;
	try { promotion(); assert(false); } catch (std::runtime_error const &) {}
	sound.promotion_index--;
	assert(promotion() == &map.promotion);
}
""",
        ))
        run_probe(source, includes=[Path(__file__).resolve().parents[1] / "include"])
