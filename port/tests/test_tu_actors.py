"""Exercise TU actor placement choices with isolated map and inventory data."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


class TUActorPlacement(unittest.TestCase):
    def test_character_variants(self):
        actors = "ai/actors.cpp"
        source = "\n".join((
            r"""
#include <assert.h>
#include <limits.h>
#include <string.h>
#define OPENH2_NATIVE
#define NONE (-1)
#define SHORT_MAX SHRT_MAX
#define csmemset memset
#define match_assert(file, line, expression) assert(expression)
typedef long string_id;
enum { _string_id_empty_string = 0 };
""",
            section("tag_files/tag_groups.h", "struct tag_block\n", "\n};"),
            section("tag_files/tag_groups.h", "#ifdef DEBUG\n#define TAG_BLOCK_GET_ELEMENT", "\n#endif"),
            section("ai/character_definitions.h", "struct character_variant\n", "\n};"),
            section(actors, "enum\n{\n\tk_actor_firing_position_hash_buckets", "\n};"),
            r"""
struct character_definition { tag_block variants; };
static struct
{
	character_definition character;
	character_variant choices[k_maximum_character_variants];
} map;
struct s_cache_file_header { long total_tags_size, tag_data_size; };
static s_cache_file_header header = {sizeof(map), sizeof(map.choices)};
static s_cache_file_header const *cache_files_get_header() { return &header; }
static void *cache_file_globals_get_tags_header() { return &map; }
static character_definition *character_definition_get(long) { return &map.character; }
struct actor_iterator { long count; };
struct actor_datum { struct { long character_definition_index, unit_index; } meta; };
struct unit_datum { struct { long model_variant_index; } object; };
static actor_datum actor = {{1, 0}};
static unit_datum unit;
static long placed, draws;
static void actor_iterator_new(actor_iterator *it, bool) { it->count = placed; }
static actor_datum *actor_iterator_next(actor_iterator *it) { return it->count-- > 0 ? &actor : nullptr; }
static unit_datum *unit_get(long) { return &unit; }
static long *get_random_seed_address() { return &draws; }
#define THIS_FILE "test"
static short _random_range(long *seed, char const *, char const *, long, short first, short end)
{
	assert(first == 0 && end > 0);
	++*seed;
	return end - 1;
}
#include "cache/cache_file_tag_blocks.h"
""",
            section(actors, "string_id actor_select_character_variant("),
            r"""
int main()
{
	auto &variants = map.character.variants;
	variants = {0, map.choices};
	assert(actor_select_character_variant(1) == _string_id_empty_string);
	for (short i = 0; i < k_maximum_character_variants; ++i)
		map.choices[i] = {i + 1, i};
	variants.count = 1;
	assert(actor_select_character_variant(1) == 1 && !draws);
	variants.count = k_maximum_character_variants;
	assert(actor_select_character_variant(1) == k_maximum_character_variants && draws == 1);
	variants.count++;
	assert(actor_select_character_variant(1) == _string_id_empty_string && draws == 1);
	variants.count--;
	header.total_tags_size--;
	assert(actor_select_character_variant(1) == _string_id_empty_string && draws == 1);
	header.total_tags_size++;
	placed = 1;
	unit.object.model_variant_index = k_maximum_character_variants - 1;
	assert(actor_select_character_variant(1) == k_maximum_character_variants - 1 && draws == 2);
}
""",
        ))
        run_probe(source, includes=[Path(__file__).resolve().parents[1] / "include"])

    def test_inventory_grant(self):
        run_probe("\n".join((
            r"""
#include <assert.h>
#define OPENH2_NATIVE
#define match_assert(file, line, expression) assert(expression)
""",
            section("units/units.h", "enum\n{\n\t_unit_grenade_human_fragmentation", "\n};"),
            r"""
struct unit_datum { struct { char grenade_counts[k_unit_grenade_types_count]; } unit; };
static unit_datum player;
static short selected = -1;
static unit_datum *unit_get(long) { return &player; }
static void unit_set_desired_grenade_type(long, short type) { selected = type; }
""",
            section("units/units.cpp", "short unit_add_grenade_type_to_inventory("),
            r"""
int main()
{
	assert(unit_add_grenade_type_to_inventory(0, 0, 1) == 1 && selected == 0);
	assert(!unit_add_grenade_type_to_inventory(0, -1, 1));
	assert(!unit_add_grenade_type_to_inventory(0, k_unit_grenade_types_count, 1));
	assert(!unit_add_grenade_type_to_inventory(0, 0, -1));
	assert(selected == 0 && player.unit.grenade_counts[0] == 1);
	short last = k_unit_grenade_types_count - 1;
	assert(unit_add_grenade_type_to_inventory(0, last, 2) == 2 && selected == last);
}
""",
        )))
