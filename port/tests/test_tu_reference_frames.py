"""Exercise TU reference frame refresh and verification with isolated object state."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


def reference_frame_source():
    frames = "ai/ai_reference_frame.cpp"
    header = "ai/ai_reference_frame.h"
    sector = "ai/sector.h"
    return "\n".join((
        r"""
#include <assert.h>
#include <stdexcept>
#define OPENH2_NATIVE
#define NONE (-1)
#define TEST_FLAG(x, bit) ((x) & (1 << (bit)))
#define match_assert(file, line, expression) ((void)0)
typedef unsigned char byte;
""",
        section("cseries/cseries.h", "#define SHORT_MAX ", "\n"),
        section("tag_files/tag_groups.h", "struct tag_block\n", "\n};"),
        section("tag_files/tag_groups.h", "#ifdef DEBUG\n#define TAG_BLOCK_GET_ELEMENT", "\n#endif"),
        section(header, "enum\n{\n\tk_maximum_reference_frames_per_map", "\n};"),
        section(header, "struct ai_reference_frame\n", "\n};"),
        section(sector, "enum\n{\n\t_pathfinding_object_mobile_bit", "\n};"),
        section(sector, "struct environment_object_node_reference\n", "\n};"),
        section(sector, "struct pathfinding_object_reference\n", "\n};"),
        section(sector, "struct pathfinding_data\n", "\n};"),
        r"""
static ai_reference_frame frames[k_maximum_reference_frames_per_map];
static ai_reference_frame *g_ai_reference_frame_data = frames;
static short environment_object_get_object_ref_index(long) { return 0; }
struct object_datum { struct { struct { short cluster_index; } location; } object; };
static object_datum object;
static long const _object_mask_all = -1;
static object_datum *object_get_and_verify_type(long index, long)
{
	assert(index == 12);
	return &object;
}
""",
        section(frames, "static void ai_reference_frame_check("),
        section(frames, "bool environment_object_refresh_reference_frame("),
        section(frames, "bool ai_reference_frame_verify("),
    ))


class TUReferenceFrames(unittest.TestCase):
    def test_reference_frames(self):
        run_probe(reference_frame_source() + r"""
int main()
{
	short const last = k_maximum_reference_frames_per_map - 1;
	environment_object_node_reference nodes[] = {{0}, {NONE}, {last, 2, true}};
	pathfinding_object_reference ref = {};
	ref.flags = 1 << _pathfinding_object_mobile_bit;
	ref.nodes = {3, nodes};
	pathfinding_data data = {};
	data.object_refs = {1, &ref};
	auto refresh = [&]() { environment_object_refresh_reference_frame(&data, 12); };
	refresh();
	assert(frames[0].object_index == 12 && frames[0].node_index == 0);
	assert(frames[last].object_index == 12 && frames[last].node_index == 2);
	assert(frames[last].projection_axis == 2 && frames[last].projection_sign);
	assert(ai_reference_frame_verify(NONE) && ai_reference_frame_verify(last));
	assert(!ai_reference_frame_verify(last + 1) && !ai_reference_frame_verify(-2));
	frames[0].object_index = NONE;
	short indices[] = {-2, last + 1};
	for (short index : indices)
	{
		nodes[2].reference_frame_index = index;
		try { refresh(); assert(false); } catch (std::runtime_error const &) {}
		assert(frames[0].object_index == NONE);
	}
	nodes[2].reference_frame_index = last;
	g_ai_reference_frame_data = nullptr;
	assert(!ai_reference_frame_verify(last));
	try { refresh(); assert(false); } catch (std::runtime_error const &) {}
	g_ai_reference_frame_data = frames;
	refresh();
	assert(ai_reference_frame_verify(0));
}
""")
