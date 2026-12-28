"""Exercise TU recording selection and playback data on desktop x86."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


def recording_source():
    header = "cutscene/recorded_animation_definitions.h"
    control = "cutscene/recorded_animation_initialize.cpp"
    playback = "cutscene/recorded_animations.cpp"
    return "\n".join((
        r"""
#include <assert.h>
#include <stddef.h>
#include <string.h>
#define OPENH2_NATIVE
#define csmemcpy memcpy
#define FLAG(x) (1u << (x))
#define NONE (-1)
#define MAX(x,y) ((x) > (y) ? (x) : (y))
typedef unsigned char byte;
typedef unsigned short word;
typedef float real;
struct real_vector2d { real v[2]; };
struct real_vector3d { real v[3]; };
typedef real_vector2d real_euler_angles2d;
/* The size check walks the original maps without applying their destination offsets. */
struct byte_swap_definition {};
byte_swap_definition byte_bs_definition, word_bs_definition, long_bs_definition;
byte_swap_definition real_vector2d_bs_definition, real_vector3d_bs_definition;
enum { _unit_weapon_set_primary, _unit_weapon_set_secondary };
struct unit_control_data
{
	long animation_seat, aiming_speed, control_flags;
	struct { long set_identifier, weapon_indices[2]; } weapon_set;
	long throttle, facing_vector, aiming_vector, looking_vector;
	long primary_trigger, grenade_index, zoom_level;
};
""",
        section("memory/data.h", "#define DATUM_INDEX_TO_ABSOLUTE_INDEX(", "\n"),
        section("tag_files/tag_groups.h", "struct tag_block\n", "\n};"),
        section("tag_files/tag_groups.h", "#ifdef DEBUG\n#define TAG_BLOCK_GET_ELEMENT", "\n#endif"),
        section("cache/cache_files.h", "struct cache_file_tag_instance\n", "\n};"),
        r"""
#ifdef DEBUG
static void *tag_block_get_element_with_size(tag_block const *block, long index, long size)
{
	assert(index >= 0 && index < block->count);
	return (byte *)block->address + index * size;
}
#endif
struct scenario { tag_block recorded_animations; };
static cache_file_tag_instance instance;
static cache_file_tag_instance *global_tag_instances = &instance;
static long global_scenario_index;
static scenario *global_scenario_try_and_get() { return (scenario *)global_tag_instances[0].base_address; }
""",
        section("tag_files/tag_groups.h", "struct tag_data\n", "\n};"),
        section(header, "enum\n{\n\tRECORDED_ANIMATION_VERSION", "\n};"),
        section(header, "struct recorded_animation_definition\n", "\n};"),
        section(header, "struct direction_playback_controller\n", "\n};"),
        section(header, "struct animation_playback_controller\n", "\n};"),
        section("cutscene/recorded_animation_playback.h", "enum\n{\n\t_control_vector_facing_bit", "/* ---------- forward declarations */"),
        section("cutscene/recorded_animation_playback_v1.h", "enum\n{\n\t_playback_v1_nothing", "/* ---------- forward declarations */"),
        section(control, "struct unit_control_data_entry\n", "\n};"),
        section(control, "static unit_control_data_entry unit_control_v1_map[]", "\n};\n\n/* ---------- public code */"),
        section(control, "long recorded_animation_unit_control_size("),
        "struct animation_playback {};\nstatic animation_playback v1_playback, current_playback;",
        section(playback, "static animation_playback *playback_codec[", "\n};"),
        section(playback, "static long recorded_animation_event_size_v1(", "\n}\n#endif").removesuffix("#endif"),
    ))


class TURecordings(unittest.TestCase):
    def test_recording_selection(self):
        source = recording_source() + r"""
int main()
{
	/* Byte counts in TU apply_funcs order. Current headers also carry a variable time delta. */
	byte const legacy[] = {4, 4, 6, 6, 6, 6, 12, 4, 4, 16, 16, 16, 16, 16, 16, 16, 6, 12, 12, 12, 12, 12, 12, 12};
	byte const payload[] = {0, 0, 1, 1, 4, 2, 8, 2, 2, 2, 2, 2, 2, 2, 2, 4, 4, 4, 4, 4, 4, 4, 4, 2};
	byte const delta[] = {0, 0, 1, 2};
	static_assert(sizeof(legacy) == NUMBER_OF_PLAYBACK_V1_EVENTS);
	static_assert(sizeof(payload) == NUMBER_OF_PLAYBACK_EVENTS);
	for (short type = 0; type < NUMBER_OF_PLAYBACK_V1_EVENTS; type++)
		assert(recorded_animation_event_size_v1(type) == legacy[type]);
	for (byte type = 0; type < NUMBER_OF_PLAYBACK_EVENTS; type++)
	{
		for (byte time = 0; time < NUMBER_OF_TIME_DELTAS; time++)
		{
			animation_event_header header = {time, type};
			assert(recorded_animation_event_size(header) == 1 + delta[time] + payload[type]);
		}
	}
	struct
	{
		scenario definition;
		recorded_animation_definition recording;
		byte storage[128];
	} tag = {};
	global_tag_instances[0].base_address = &tag.definition;
	global_tag_instances[0].size = sizeof(tag);
	tag.definition.recorded_animations = {1, &tag.recording};
	recorded_animation_definition &recording = tag.recording;
	recording.animation_data.address = tag.storage;
	long const controls[] = {60, 60, 64, 66, 68};
	for (byte version = 1; version <= RECORDED_ANIMATION_VERSION; ++version)
	{
		recording.version = version;
		for (byte unit = 0; unit <= RECORDED_ANIMATION_UNIT_CONTROL_DATA_VERSION; ++unit)
		{
			recording.unit_control_data_version = unit;
			long offset = controls[unit];
			memset(tag.storage, 0, sizeof(tag.storage));
			if (version == 4)
			{
				offset += sizeof(animation_playback_controller);
				animation_event_header event = {_time_delta_byte, _playback_aiming_speed_set};
				animation_event_header end = {_time_delta_one, _playback_end};
				memcpy(tag.storage + offset, &event, sizeof(event));
				tag.storage[offset + 1] = 2;
				offset += sizeof(event) + 2;
				memcpy(tag.storage + offset, &end, sizeof(end));
				offset += sizeof(end);
			}
			else
			{
				aiming_speed_set_event_v1 event = {_playback_v1_aiming_speed_set, 1, 0};
				animation_event_v1 end = {_playback_v1_end, 1};
				memcpy(tag.storage + offset, &event, sizeof(event));
				offset += sizeof(event);
				memcpy(tag.storage + offset, &end, sizeof(end));
				offset += sizeof(end);
			}
			recording.animation_data.size = offset;
			assert(recorded_animation_can_start(0, nullptr));
			assert(recorded_animation_can_start(NONE, &recording));
			recording.animation_data.size--;
			assert(!recorded_animation_can_start(0, nullptr));
		}
	}
	recording.animation_data.size++;
	recording.version = 0;
	assert(!recorded_animation_can_start(0, nullptr));
	recording.version = RECORDED_ANIMATION_VERSION;
	recording.unit_control_data_version = RECORDED_ANIMATION_UNIT_CONTROL_DATA_VERSION + 1;
	assert(!recorded_animation_can_start(0, nullptr));
	recording.unit_control_data_version = RECORDED_ANIMATION_UNIT_CONTROL_DATA_VERSION;
	assert(!recorded_animation_can_start(NONE, nullptr));
	assert(!recorded_animation_can_start(1, nullptr));
	global_tag_instances[0].size = sizeof(tag) - sizeof(tag.storage);
	assert(!recorded_animation_can_start(0, nullptr));
	global_tag_instances[0].size = sizeof(tag);
	assert(recorded_animation_can_start(0, nullptr));
}
"""
        run_probe(source)
        run_probe("#define DEBUG\n" + source)
