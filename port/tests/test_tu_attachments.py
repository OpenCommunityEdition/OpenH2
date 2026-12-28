"""Run TU cloth attachment and antenna creation with isolated tag storage."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


class TUAttachments(unittest.TestCase):
    def test_attachments(self):
        cloth = "objects/widgets/cloth.cpp"
        antenna = "objects/widgets/antenna.cpp"
        source = "\n".join((
            r"""
#include <assert.h>
#include <math.h>
#include <stddef.h>
#define OPENH2_NATIVE
#define NONE (-1)
#define NUMBEROF(a) (sizeof(a) / sizeof((a)[0]))
#define TEST_BIT(x, bit) ((x) & (1UL << (bit)))
#define FLAG(bit) (1UL << (bit))
#define match_assert(file, line, condition) assert(condition)
enum { LONG_BITS = 32, LONG_BITS_BITS = 5, k_cloth_new_iterations = 5 };
typedef long string_id;
typedef float real;
typedef unsigned short word;
struct real_point2d { real x, y; };
struct real_point3d { union { struct { real x,y,z; }; real n[3]; }; };
struct real_vector3d { real i, j, k; };
struct s_datum_header { short identifier; };
""",
            section("cseries/cseries.h", "#define VALID_INDEX(", "\n"),
            section("cseries/cseries.h", "#define BIT_VECTOR_SIZE_IN_LONGS(", "\n\n"),
            section("tag_files/tag_groups.h", "struct tag_block\n", "\n};"),
            section("tag_files/tag_groups.h", "struct tag_reference\n", "\n};"),
            section("tag_files/tag_groups.h", "#ifdef DEBUG\n#define TAG_BLOCK_GET_ELEMENT", "\n#endif"),
            section("objects/widgets/cloth.h", "enum\n{\n\tk_maximum_cloths", "\n\ttag_block links;\n};"),
            section("objects/widgets/antenna_definitions.h", "enum\n{\n\tMAXIMUM_NUMBER_OF_ANTENNA_VERTICES", "\n};"),
            section(cloth, "struct cloth_vertex\n", "\n\tshort attachment_count;\n};"),
            section(antenna, "struct antenna_vertex_datum\n", "\n};\n\n/* ---------- prototypes */"),
            r"""
struct antenna_vertex { short sequence_index; real length_to_next; real_vector3d vector_to_next; };
struct antenna_definition { tag_block vertices; tag_reference texture; };
struct bitmap_group { tag_block sequences; real sprite_spacing; };
struct bitmap_group_sequence { tag_block sprites; };
struct bitmap_group_sprite { long bitmap_index; struct { real x0, x1; } bounds; };
struct bitmap_data { long width; };
static bitmap_group *bitmap_group_get(long) { assert(false); return nullptr; }
static bitmap_data *bitmap_group_try_and_get_bitmap(long, long) { return nullptr; }
static struct
{
	cloth_vertex_definition vertices[k_maximum_vertices_per_cloth];
	cloth_index_definition indices[3];
	cloth_link_definition link;
	antenna_vertex points[MAXIMUM_NUMBER_OF_ANTENNA_VERTICES];
} tags;
struct s_cache_file_header { long total_tags_size, tag_data_size; };
static s_cache_file_header header = {sizeof(tags),sizeof(tags)};
static auto *cache_files_get_header() { return &header; }
static auto *cache_file_globals_get_tags_header() { return &tags; }
#include "cache/cache_file_tag_blocks.h"
static antenna_definition antenna_tag;
static cloth_definition cloth_tag;
static antenna_datum wire;
static cloth_datum fabric;
#define antenna_definition_get(index) (&antenna_tag)
#define antenna_get(index) (&wire)
#define tag_get(group, index) (&cloth_tag)
#define DATUM_GET(data, index, type) (&fabric)
static long allocations;
#define datum_new(data) (++allocations)
#define datum_delete(data, index) (--allocations)
struct object_marker { struct { real_point3d position; } matrix; };
static long object_get_markers_by_string_id(long, long, object_marker *markers, long count)
{
	assert(count >= 3);
	for (long i = 0; i < 3; i++)
		markers[i] = {};
	return 3;
}
static void object_get_bounding_sphere(long, real_point3d *, real *) {}
static void point_from_line3d(real_point3d const *, real_vector3d const *, real, real_point3d *) {}
static void cloth_constrain_positions_relaxation(long) {}
""",
            section(antenna, "long antenna_new("),
            section(cloth, "static bool cloth_indices_valid("),
            section(cloth, "static bool cloth_definition_valid("),
            section(cloth, "static bool cloth_setup_attachments(long cloth_datum_index)\n{"),
            section(cloth, "static bool cloth_new_attachment(long cloth_datum_index, long object_index)\n{"),
            section(cloth, "long cloth_new("),
            r"""
int main()
{
	cloth_tag.vertices = {NUMBEROF(tags.vertices),tags.vertices};
	cloth_tag.indices = cloth_tag.strip_indices = {3,tags.indices};
	cloth_tag.links = {1,&tags.link};
	cloth_tag.grid[0] = 16;
	cloth_tag.grid[1] = 8;
	auto reject = [] { assert(cloth_new(0, 0) == NONE && allocations == 0); };
	cloth_tag.vertices.count++;
	reject();
	cloth_tag.vertices.count--;
	cloth_tag.indices.count--;
	reject();
	cloth_tag.indices.count++;
	tags.indices[2].index = -1;
	reject();
	tags.indices[2].index = 127;
	tags.link.indices[1] = 128;
	reject();
	tags.link.indices[1]--;
	cloth_tag.grid[1]++;
	reject();
	cloth_tag.grid[1]--;
	assert(cloth_new(0, 0) != NONE && fabric.attachments[2].vertex_index == 112);
	antenna_tag.texture.index = NONE;
	antenna_tag.vertices = {NUMBEROF(tags.points) + 1,tags.points};
	assert(antenna_new(0, 0) == NONE && allocations == 1);
	antenna_tag.vertices.count--;
	tags.points[0].vector_to_next.i = 1;
	assert(antenna_new(0, 0) != NONE && wire.vertices[MAXIMUM_NUMBER_OF_ANTENNA_VERTICES].p.x == 1);
}
""",
        ))
        run_probe(source, includes=[Path(__file__).resolve().parents[1] / "include"])
