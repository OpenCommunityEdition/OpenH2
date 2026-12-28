"""Exercise TU channel selection with isolated playback state."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


class TUChannelSummary(unittest.TestCase):
    def test_summary(self):
        source = "\n".join((
            r"""
#include <assert.h>
#include <stdexcept>
#define OPENH2_NATIVE
#define NONE (-1)
#define NUMBEROF(a) (sizeof(a) / sizeof((a)[0]))
#define match_assert(file, line, expression) ((void)0)
""",
            section("sound/sound_manager_internals.h", "struct sound_channel_summary\n", "\n};"),
            r"""
struct s_cache_file_sound_definition { short class_index; };
struct sound_channel_datum { long sound_index, type_index; };
struct tracker_data { bool (*identifiers_are_equivalent)(long, void *, long, void *); };
struct sound_datum
{
	long definition_index, source_identifier, start_time;
	tracker_data *tracker;
	void *track_data;
};
static sound_channel_summary summary;
static sound_channel_datum channels[NUMBEROF(summary.like_definition_channels) + 1];
static sound_datum sounds[NUMBEROF(channels) + 1];
static s_cache_file_sound_definition definition;
static struct { short maximum_number_per_definition, maximum_number_per_object; } limits;
static struct { long channel_count, render_time; } state;
static auto *g_sound_manager_globals = &state;
static auto *sound_get(long i) { return &sounds[i]; }
static auto *channel_get(long i) { return &channels[i]; }
static auto *sound_definition_get(long) { return &definition; }
static bool sound_valid_for_channel(s_cache_file_sound_definition const *, long) { return true; }
static auto *sound_class_get(long) { return &limits; }
""",
            section("sound/sound_manager.cpp", "void sound_channel_summary_build("),
            r"""
int main()
{
	short const count = NUMBEROF(summary.like_definition_channels);
	for (short i = 0; i <= count; i++)
		channels[i].sound_index = i + 1;
	tracker_data tracker = {};
	for (auto &sound : sounds)
		sound.tracker = &tracker;
	auto build = [] {
		try { sound_channel_summary_build(&summary, 0); }
		catch (std::runtime_error const &) { return false; }
		return true;
	};
	limits = {count, count};
	state.channel_count = count;
	assert(build() && summary.like_source_count == count && summary.like_definition_count == count);
	assert(summary.like_source_channels[count - 1] == count - 1);
	limits.maximum_number_per_object++;
	assert(!build());
	limits.maximum_number_per_object--;
	limits.maximum_number_per_definition++;
	assert(!build());
	limits.maximum_number_per_definition--;
	state.channel_count++;
	assert(!build());
	state.channel_count--;
	sounds[1].source_identifier = NONE;
	assert(build() && summary.like_source_count == count - 1 && summary.like_definition_count == count);
}
""",
        ))
        run_probe(source)
