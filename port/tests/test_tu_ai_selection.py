"""Exercise TU friend and starting location selection with isolated actor lists."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


class TUAISelection(unittest.TestCase):
    def test_friend_pills(self):
        ai = "ai/ai.cpp"
        run_probe("\n".join((
            r"""
#include <assert.h>
#include <stddef.h>
#define OPENH2_NATIVE
#define NONE (-1)
#define FLAG(bit) (1UL << (bit))
enum { _object_type_biped, _object_mask_biped, _prop_status_acknowledged, _campaign_team_player };
typedef float real;
struct real_point3d { real x, y, z; };
typedef real_point3d real_vector3d;
""",
            section(ai, "enum\n{\n\tk_maximum_line_of_fire_pills", "\n};"),
            section(ai, "struct line_of_fire_pill\n", "\n};"),
            r"""
struct actor_datum
{
	struct { long unit_index, clump_index, team_index; } meta;
	struct { long root_vehicle_index; } input;
};
static actor_datum actor = {{0, 0, 0}, {NONE}};
static actor_datum *actor_get(long) { return &actor; }
static long friends;
struct clump_actor_iterator { long index; };
static void clump_actor_iterator_new(clump_actor_iterator *it, long) { it->index = 0; }
static actor_datum *clump_actor_iterator_next(clump_actor_iterator *it)
{
	actor.meta.unit_index = ++it->index;
	return it->index <= friends ? &actor : NULL;
}
static long object_get_type(long) { return _object_type_biped; }
struct actor_prop_ref_iterator { long index; };
struct prop_ref_datum { long prop_index, status, object_index; };
struct prop_state { bool dead, enemy; long vehicle_index; };
struct object_datum { struct { struct { long get_type() { return _object_type_biped; } } object_identifier; } object; };
static void actor_prop_ref_iterator_new(actor_prop_ref_iterator *, long) {}
static prop_ref_datum *actor_prop_ref_iterator_next(actor_prop_ref_iterator *) { return NULL; }
static prop_state *prop_state_get(prop_ref_datum *) { return NULL; }
static prop_state *prop_get(long) { return NULL; }
static object_datum *object_get(long) { return NULL; }
static bool game_team_is_enemy(long, long) { return false; }
struct player_datum { long unit_index; };
static player_datum player_data[] = {{80}, {81}};
template<typename T> struct c_data_iterator
{
	long index;
	void begin(T *) { index = NONE; }
	bool next() { return ++index < 2; }
	T *get_datum() { return &player_data[index]; }
};
struct unit_datum { struct { long parent_object_index; } object; };
static unit_datum *unit_get(long) { static unit_datum unit = {{NONE}}; return &unit; }
static long ai_get_root_vehicle(long index) { return index; }
static long prop_ref_get_by_object_index(long, long, bool) { return NONE; }
static void ai_generate_line_of_fire_pill(long unit, long, line_of_fire_pill *pill)
{
	pill->object_index = unit;
}
""",
            section(ai, "static short ai_find_line_of_fire_friend_pills(long actor_index, short max_pill_count, line_of_fire_pill *pills)\n{"),
            r"""
int main()
{
	const short count = k_maximum_line_of_fire_pills;
	line_of_fire_pill pills[count + 2] = {};
	for (friends = count; friends >= count - 2; friends--)
	{
		assert(ai_find_line_of_fire_friend_pills(0, count, pills) == count);
		assert(pills[friends - 1].object_index == friends);
		for (long i = friends; i < count; i++)
			assert(pills[i].object_index == 80 + i - friends);
		assert(!pills[count].object_index && !pills[count + 1].object_index);
	}
}
""",
        )))

    def test_starting_locations(self):
        header = "cseries/cseries.h"
        run_probe("\n".join((
            r"""
#include <assert.h>
#include <string.h>
#define OPENH2_NATIVE
#define NONE (-1)
#define FLAG(bit) (1UL << (bit))
#define csmemset memset
""",
            section(header, "#define NUMBEROF(", "\n"),
            section(header, "#define LONG_BITS ", "\n"),
            section(header, "#define LONG_BITS_BITS ", "\n"),
            section(header, "#define BIT_VECTOR_TEST_FLAG(", "\n\n"),
            section("tag_files/tag_groups.h", "struct tag_block\n", "\n};"),
            section("tag_files/tag_groups.h", "#ifdef DEBUG\n#define TAG_BLOCK_GET_ELEMENT", "\n#endif"),
            r"""
enum { _ai_index_squad, _ai_index_squad_group };
#define AI_INDEX_GET_TYPE(i) (i)
#define DATUM_INDEX_TO_ABSOLUTE_INDEX(i) (i)
#define DATUM_GET(data, i, type) (&actors[i])
#define error(...) assert(false)
typedef float real;
typedef long real_point3d;
const real k_real_max = 1000;
struct actor_starting_location_definition { long position; };
struct squad_definition { tag_block starting_locations; };
static actor_starting_location_definition starts[LONG_BITS];
static squad_definition definition;
struct scenario { tag_block ai_squads; };
static scenario *global_scenario_get() { static scenario map = {{1, &definition}}; return &map; }
struct squad_datum {};
struct ai_index_squad_iterator { long squad_index; };
static void ai_index_squad_iterator_new(long, ai_index_squad_iterator *it) { it->squad_index = NONE; }
static squad_datum *ai_index_squad_iterator_next(ai_index_squad_iterator *it)
{
	static squad_datum squad;
	return ++it->squad_index == 0 ? &squad : NULL;
}
struct actor_datum
{
	struct { long unit_index, target_squad_index, next_actor_index, squad_index; } meta;
	struct { struct { long body_position; } position; } input;
};
static actor_datum actors[257];
static struct globals { long first_squadless_actor_index; } data;
static globals *ai_globals = &data;
struct squad_actor_iterator { long index; };
static void squad_actor_iterator_new(squad_actor_iterator *it, long) { it->index = NONE; }
static actor_datum *squad_actor_iterator_next(squad_actor_iterator *it)
{
	return ++it->index < data.first_squadless_actor_index ? &actors[it->index] : NULL;
}
static bool actor_runtime_within_structure_bsp(long) { return false; }
static real ai_distance_squared3d(long *a, long *) { return (real)*a; }
static void ai_point_get_position(long *a, long *b) { *b = *a; }
static void object_stop_having_parent(long) {}
static long moved, placed;
static void object_set_position(long unit, long *point, void *, void *, void *)
{
	assert(unit == moved && *point == moved % LONG_BITS);
	moved++;
}
static bool actor_switch_bsp(long) { return true; }
static void squadless_detach_actor(long) {}
static void squad_attach_actor(long, short, bool) {}
static void squad_detach_actor(long, bool) {}
static void squadless_attach_actor(long) {}
static void ai_handle_squad_placement(long) { placed++; }
""",
            section("ai/ai_script.cpp", "void ai_scripting_teleport_to_starting_location_if_outside_bsp("),
            r"""
int main()
{
	for (long i = 0; i < LONG_BITS; i++)
		starts[i].position = i;
	for (long i = 0; i < 257; i++)
		actors[i].meta = {i, 0, i == 256 ? NONE : i + 1, 0};
	definition.starting_locations = {LONG_BITS, starts};
	auto teleport = []() { ai_scripting_teleport_to_starting_location_if_outside_bsp(_ai_index_squad); };
	data.first_squadless_actor_index = 257;
	teleport();
	assert(!moved && !placed);
	data.first_squadless_actor_index = 128;
	teleport();
	assert(!moved && !placed);
	actors[255].meta.next_actor_index = NONE;
	definition.starting_locations.count++;
	teleport();
	assert(!moved && !placed);
	definition.starting_locations.count--;
	teleport();
	assert(moved == 256 && placed == 1);
}
""",
        )))
