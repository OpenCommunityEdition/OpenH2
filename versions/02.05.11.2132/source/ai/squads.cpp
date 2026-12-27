/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_firing_position.h"
#include "ai/actor_perception.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/ai_debug.h"
#include "ai/ai_orders.h"
#include "ai/ai_scenario_definitions.h"
#include "ai/ai_script.h"
#include "ai/character_definitions.h"
#include "ai/clump.h"
#include "ai/firing_positions.h"
#include "ai/props.h"
#include "ai/squads.h"
#include "ai/styles.h"
#include "ai/zone.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "editor/editor_stubs.h"
#include "game/game.h"
#include "game/game_allegiance.h"
#include "game/game_time.h"
#include "game/players.h"
#include "main/console.h"
#include "math/integer_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/object_scenario_definitions.h"
#include "objects/objects.h"
#include "physics/bsp3d.h"
#include "physics/collision_bsp_definitions.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "scenario/scenario_constants.h"
#include "scenario/scenario_object_definitions.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/unit_action_system.h"
#include "units/unit_definitions.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"
#include "units/vehicles.h"

#include <math.h>
#include <string.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\ai\\squads.cpp"

#define MAXIMUM_SQUADS_PER_MAP 125
#define MAXIMUM_SQUAD_GROUPS_PER_MAP 100

enum
{
	SQUAD_UPDATE_TICKS = TICKS_PER_SECOND / 2,
	SQUAD_ACTIVATION_UPDATE_TICKS = TICKS_PER_SECOND,
	SQUAD_STATUS_UPDATE_TICKS = 2 * TICKS_PER_SECOND,
	SQUAD_REMAIN_ACTIVE_TICKS = 5 * TICKS_PER_SECOND,
	SQUAD_POST_COMBAT_DELAY_TICKS = 4 * TICKS_PER_SECOND
};

/* ---------- macros */

#define SQUAD_GET(squad_index) (DATUM_GET(squad_data, squad_index, squad_datum))
#define SQUAD_GROUP_GET(squad_group_index) (DATUM_GET(squad_group_data, squad_group_index, squad_group_datum))
#define squad_definition_get(squad_index) (TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_squads, DATUM_INDEX_TO_ABSOLUTE_INDEX(squad_index), struct squad_definition))
#define squad_group_definition_get(squad_group_index) (TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_squad_groups, DATUM_INDEX_TO_ABSOLUTE_INDEX(squad_group_index), struct squad_group_definition))

/* ---------- prototypes */

void squad_new(squad_definition *squad_definition);
void squad_group_new(squad_group_definition *squad_group_definition);
short squad_placement_find_seat(long vehicle_index, short seat_type, short *num_filled);
long squad_placement_find_vehicle(short vehicle_palette_index, short seat_type, long vehicle_list, short *vehicle_seat_index);
void squads_test_activation(void);
void squad_groups_test_activation(void);
void squad_group_test_activation(long squad_group_index);
void squad_groups_update_status(void);
void squad_group_update_status(long squad_group_index);
void squads_update_orders(void);
void squad_group_update_orders(long squad_group_index, long forced_order_index);
void squad_update_orders(long squad_index, long forced_order_index);
void squad_group_change_order(long squad_group_index, short order_index, bool locked);
void hierarchical_set_orders_helper(long squad_group_index, short order_index, bool root);
static void squad_post_combat(long squad_index);
static void squad_update_timers(long squad_index);
static long squad_place_actor(short squad_index, short starting_location_index);
static short squad_get_actor_starting_location(long squad_index, long *unused_locations);
static void squad_reset_starting_locations(short squad_index, long *unused_locations);
static bool squad_activate(long squad_index);
static void squad_deactivate(long squad_index);
static void squad_group_activate(long squad_group_index);
static void squad_clear_pursuit(long squad_index);
void calculate_dynamic_areas(long squad_index, long order_index);
void squad_group_add_group_child(long parent_index, long child_index);
void squad_group_add_leaf_child(long parent_index, long child_index);
void debug_print_orders(char *name, long old_order_index, long new_order_index);

/* ---------- globals */

unsigned long style_all[BIT_VECTOR_SIZE_IN_LONGS(k_behavior_names_count)];
s_data_array *squad_data;
s_data_array *squad_group_data;

#ifdef TAG_BUILD

/* ---------- old versions of the tag structures */

struct move_position
{
	real_point3d position;
	real facing;
	real weight;
	real time_lower_bound;
	real time_upper_bound;
	short animation_index;
	char sequence_id;
	byte pad1F;
	unsigned long unused20[11];
	long surface_index;
};

struct actor_starting_location_definition_v1
{
	real_point3d position;
	real facing;
	short cluster_index;
	short pad12[3];
	short character_palette_index;
	short weapon_palette_index;
	unsigned long unused1C[3];
	tag_reference weapon;
	unsigned long unused38[3];
	short grenade_type;
	short pad46;
};

struct actor_starting_location_definition_v2
{
	actor_starting_location_definition definition;
	unsigned long unused4C;
};

struct squad_definition_v1
{
	char name[32];
	unsigned long unused20[2];
	unsigned long flags;
	short pad2C;
	short team_index;
	unsigned long unused30[7];
	short parent_index;
	short maneuver_to_squad_index;
	real squad_delay_time;
	unsigned long unused54[10];
	short normal_diff_count;
	short insane_diff_count;
	short major_upgrade;
	short pad82[3];
	short character_palette_index;
	short initial_zone_index;
	short weapon_palette_index;
	short pad8E;
	tag_reference weapon;
	unsigned long unusedA0[2];
	short grenade_type;
	short initial_orders_index;
	unsigned long unusedAC[6];
	tag_block move_positions;                     /* move_position */
	tag_block starting_locations;                 /* actor_starting_location_definition */
	unsigned long unusedDC[3];
};

/* ---------- tag definitions */

/* not used by any of the versions */
TAG_FLAGS(actor_starting_location_flags, k_actor_starting_location_flags_count)
{
	"required"
};

TAG_ENUM(actor_seat_type_enum, k_ai_placement_seat_preference_count)
{
	"DEFAULT",
	"passenger",
	"gunner",
	"driver",
	"small cargo",
	"large cargo",
	"NO driver",
	"NO vehicle"
};

static TAG_REFERENCE_DEFINITION(starting_weapon_reference, WEAPON_DEFINITION_TAG);

tag_field actor_starting_location_fields_v1[] =
{
	{ _field_real_point3d, "position" },
	{ _field_angle, "facing:degrees" },
	FIELD_PAD(2),
	FIELD_PAD(6),
	{ _field_short_block_index, "character type", &character_palette_block },
	{ _field_short_block_index, "initial weapon", &scenario_weapon_palette_block },
	FIELD_PAD(12),
	{ _field_tag_reference, "weapon reference (DO NOT USE)*", &starting_weapon_reference },
	FIELD_PAD(12),
	{ _field_enum, "grenade type", &global_ai_grenade_type_enum },
	FIELD_PAD(2),
	FIELD_TERMINATOR
};

bool translate_starting_locations_v1_v2(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	if (version == 0 && old_element_size == sizeof(actor_starting_location_definition_v1))
	{
		actor_starting_location_definition_v1 *old_location = (actor_starting_location_definition_v1 *)old_elements;
		actor_starting_location_definition_v2 *new_location = (actor_starting_location_definition_v2 *)new_elements;

		new_location->definition.character_palette_index = old_location->character_palette_index;
		new_location->definition.cluster_index = old_location->cluster_index;
		new_location->definition.facing = old_location->facing;
		new_location->definition.grenade_type = old_location->grenade_type;
		new_location->definition.position = old_location->position;
		new_location->definition.weapon_palette_index = old_location->weapon_palette_index;
		destroy_tag_reference(&old_location->weapon);

		return true;
	}

	match_assert(THIS_FILE, 133, 0);

	return false;
}

tag_field actor_starting_location_fields_v2[] =
{
	{ _field_old_string_id, "name^" },
	{ _field_real_point3d, "position" },
	{ _field_angle, "facing:degrees" },
	FIELD_SKIP(2),
	FIELD_PAD(2),
	FIELD_PAD(4),
	{ _field_short_block_index, "character type", &character_palette_block },
	{ _field_short_block_index, "initial weapon", &scenario_weapon_palette_block },
	{ _field_short_block_index, "vehicle type", &scenario_vehicle_palette_block },
	{ _field_enum, "seat type", &actor_seat_type_enum },
	FIELD_PAD(8),
	{ _field_enum, "grenade type", &global_ai_grenade_type_enum },
	FIELD_PAD(2),
	FIELD_PAD(4),
	FIELD_TERMINATOR
};

bool translate_starting_locations_v2_v3(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	if (version == 1 && old_element_size == sizeof(actor_starting_location_definition_v2))
	{
		actor_starting_location_definition_v2 *old_location = (actor_starting_location_definition_v2 *)old_elements;
		actor_starting_location_definition *new_location = (actor_starting_location_definition *)new_elements;

		new_location->name = old_location->definition.name;
		new_location->position = old_location->definition.position;
		new_location->facing = old_location->definition.facing;
		new_location->cluster_index = old_location->definition.cluster_index;
		new_location->character_palette_index = old_location->definition.character_palette_index;
		new_location->weapon_palette_index = old_location->definition.weapon_palette_index;
		new_location->vehicle_type_index = NONE;
		new_location->seat_preference = _ai_placement_seat_preference_default_bit;
		new_location->grenade_type = old_location->definition.grenade_type;

		return true;
	}

	match_assert(THIS_FILE, 204, 0);

	return false;
}

tag_field actor_starting_location_fields_v3[] =
{
	{ _field_old_string_id, "name^" },
	{ _field_real_point3d, "position" },
	{ _field_angle, "facing:degrees" },
	FIELD_SKIP(2),
	FIELD_PAD(2),
	FIELD_PAD(4),
	{ _field_short_block_index, "character type", &character_palette_block },
	{ _field_short_block_index, "initial weapon", &scenario_weapon_palette_block },
	{ _field_short_block_index, "vehicle type", &scenario_vehicle_palette_block },
	{ _field_enum, "seat type", &actor_seat_type_enum },
	FIELD_PAD(8),
	{ _field_enum, "grenade type", &global_ai_grenade_type_enum },
	FIELD_PAD(2),
	FIELD_TERMINATOR
};

static tag_field_set actor_starting_locations_field_sets[] =
{
	TAG_FIELD_SET(actor_starting_location_fields_v1, 0, translate_starting_locations_v1_v2, sizeof(actor_starting_location_definition_v1)),
	TAG_FIELD_SET(actor_starting_location_fields_v2, 0, translate_starting_locations_v2_v3, sizeof(actor_starting_location_definition_v2)),
	TAG_FIELD_SET(actor_starting_location_fields_v3, 0, NULL, sizeof(actor_starting_location_definition))
};

TAG_BLOCK_WITH_FIELD_SETS(actor_starting_locations_block, "actor_starting_locations_block", 32, actor_starting_locations_field_sets, NULL, NULL, NULL, NULL);

TAG_BLOCK(move_positions_block, 32, sizeof(move_position), NULL, NULL, NULL)
{
	{ _field_real_point3d, "position" },
	{ _field_angle, "facing:degrees" },
	{ _field_real, "weight" },
	{ _field_real_bounds, "time:seconds" },
	{ _field_short_block_index, "animation", &ai_animation_reference_block },
	{ _field_char_integer, "sequence ID#identifies this move position as belonging to a sequence, only actors whose starting locations match this sequence ID can use it (zero = no sequence)" },
	FIELD_PAD(1),
	FIELD_PAD(44),
	{ _field_long_integer, "surface index*" },
	FIELD_TERMINATOR
};

TAG_ENUM(squad_major_upgrade_enum, NUMBER_OF_SQUAD_MAJOR_UPGRADE_TYPES)
{
	"normal",
	"few",
	"many",
	"none",
	"all"
};

/* not used by any of the versions */
TAG_ENUM(squad_unique_leader_type_enum, NUMBER_OF_SQUAD_UNIQUE_LEADER_TYPES)
{
	"normal",
	"none",
	"random",
	"sgt johnson",
	"sgt lehto"
};

TAG_FLAGS(squad_flags, NUMBER_OF_SQUAD_FLAGS)
{
	"unused",
	"never search",
	"start timer immediately",
	"no timer, delay forever",
	"magic sight after timer",
	"automatic migration",
	"DEPRECATED",
	"respawn enabled",
	"blind",
	"deaf",
	"braindead",
	"3d_firing_positions",
	"initially placed"
};

TAG_ENUM(squad_team_enum, NUMBER_OF_CAMPAIGN_TEAMS)
{
	"default",
	"player",
	"human",
	"covenant",
	"flood",
	"sentinel",
	"unused1",
	"unused2",
	"unused3",
	"unused4"
};

GLOBAL_TAG_BLOCK(squad_groups_block, MAXIMUM_SQUAD_GROUPS_PER_MAP, sizeof(squad_group_definition), NULL, NULL, NULL)
{
	{ _field_string, "name^" },
	FIELD_PAD(48),
	{ _field_short_block_index, "parent", &squad_groups_block },
	{ _field_short_block_index, "initial orders", &orders_block },
	FIELD_PAD(48),
	FIELD_TERMINATOR
};

tag_field squads_v1[] =
{
	{ _field_string, "name^" },
	FIELD_PAD(8),
	{ _field_long_flags, "flags", &squad_flags },
	FIELD_PAD(2),
	{ _field_enum, "team", &squad_team_enum },
	FIELD_PAD(4),
	FIELD_PAD(4),
	FIELD_PAD(20),
	{ _field_short_block_index, "parent", &squad_groups_block },
	{ _field_short_block_index, "maneuver to squad", &squads_block },
	{ _field_real, "squad delay time:seconds" },
	FIELD_PAD(40),
	{ _field_short_integer, "normal diff count#initial number of actors on normal difficulty" },
	{ _field_short_integer, "insane diff count#initial number of actors on insane difficulty (hard difficulty is midway between normal and insane)" },
	{ _field_enum, "major upgrade", &squad_major_upgrade_enum },
	FIELD_PAD(6),
	{ _field_short_block_index, "character type", &character_palette_block },
	{ _field_short_block_index, "initial zone", &zone_block },
	{ _field_short_block_index, "initial weapon", &scenario_weapon_palette_block },
	FIELD_PAD(2),
	{ _field_tag_reference, "initial weapon (DO NOT USE)*", &starting_weapon_reference },
	FIELD_PAD(8),
	{ _field_enum, "grenade type", &global_ai_grenade_type_enum },
	{ _field_short_block_index, "initial order", &orders_block },
	FIELD_PAD(24),
	{ _field_block, "move positions", &move_positions_block },
	{ _field_block, "starting locations", &actor_starting_locations_block },
	FIELD_PAD(12),
	FIELD_TERMINATOR
};

bool translate_squads_v1_v2(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	if (version == 0 && old_element_size == sizeof(squad_definition_v1))
	{
		squad_definition_v1 *old_squad = (squad_definition_v1 *)old_elements;
		squad_definition *new_squad = (squad_definition *)new_elements;

		tag_block_delete_all_elements(&old_squad->move_positions);
		destroy_tag_reference(&old_squad->weapon);
		new_squad->vehicle_type_index = NONE;
		strcpy(new_squad->name, old_squad->name);
		new_squad->flags = old_squad->flags;
		new_squad->team_index = old_squad->team_index;
		new_squad->parent_index = old_squad->parent_index;
		new_squad->squad_delay_time = old_squad->squad_delay_time;
		new_squad->normal_diff_count = old_squad->normal_diff_count;
		new_squad->insane_diff_count = old_squad->insane_diff_count;
		new_squad->major_upgrade = old_squad->major_upgrade;
		new_squad->character_palette_index = old_squad->character_palette_index;
		new_squad->initial_zone_index = old_squad->initial_zone_index;
		new_squad->weapon_palette_index = old_squad->weapon_palette_index;
		new_squad->grenade_type = old_squad->grenade_type;
		new_squad->initial_orders_index = old_squad->initial_orders_index;
		new_squad->starting_locations = old_squad->starting_locations;

		return true;
	}

	match_assert(THIS_FILE, 428, 0);

	return false;
}

tag_field squads_v2[] =
{
	{ _field_string, "name^" },
	{ _field_long_flags, "flags", &squad_flags },
	{ _field_enum, "team", &squad_team_enum },
	{ _field_short_block_index, "parent", &squad_groups_block },
	FIELD_PAD(12),
	{ _field_real, "squad delay time:seconds" },
	FIELD_PAD(12),
	{ _field_short_integer, "normal diff count#initial number of actors on normal difficulty" },
	{ _field_short_integer, "insane diff count#initial number of actors on insane difficulty (hard difficulty is midway between normal and insane)" },
	{ _field_enum, "major upgrade", &squad_major_upgrade_enum },
	FIELD_PAD(2),
	FIELD_PAD(12),
	FIELD_EXPLANATION("Actor defaults", "The following default values are used for spawned actors"),
	{ _field_short_block_index, "vehicle type", &scenario_vehicle_palette_block },
	{ _field_short_block_index, "character type", &character_palette_block },
	{ _field_short_block_index, "initial zone", &zone_block },
	{ _field_short_block_index, "initial weapon", &scenario_weapon_palette_block },
	{ _field_enum, "grenade type", &global_ai_grenade_type_enum },
	{ _field_short_block_index, "initial order", &orders_block },
	FIELD_PAD(12),
	{ _field_block, "starting locations", &actor_starting_locations_block },
	FIELD_PAD(12),
	FIELD_TERMINATOR
};

static tag_field_set squads_field_sets[] =
{
	TAG_FIELD_SET(squads_v1, 0, translate_squads_v1_v2, sizeof(squad_definition_v1)),
	TAG_FIELD_SET(squads_v2, 0, NULL, sizeof(squad_definition))
};

TAG_BLOCK_WITH_FIELD_SETS(squads_block, "squads_block", 125, squads_field_sets, NULL, NULL, NULL, NULL);

#endif // TAG_BUILD

/* ---------- code */

void squads_initialize(void)
{
	csmemset(style_all, NONE, sizeof(style_all));

	squad_data = game_state_data_new("squad", MAXIMUM_SQUADS_PER_MAP, sizeof(squad_datum));
	match_assert(THIS_FILE, 0x290, squad_data);

	squad_group_data = game_state_data_new("squad group", MAXIMUM_SQUAD_GROUPS_PER_MAP, sizeof(squad_group_datum));
	/* an original bug: squad_group_data was meant */
	match_assert(THIS_FILE, 0x293, squad_data);
}

void squads_build_hierarchy(void)
{
	scenario *scenario = global_scenario_get();
	squad_group_datum *squad_group;
	squad_datum *squad;
	squad_group_datum *squad_group_parent;
	squad_group_definition *squad_group_def;
	squad_definition *squad_def;

	for (short squad_group_index = 0; squad_group_index < scenario->ai_squad_groups.count; squad_group_index++)
	{
		squad_group = SQUAD_GROUP_GET(squad_group_index);
		squad_group->first_group_child_index = NONE;
		squad_group->first_leaf_child_index = NONE;
		squad_group->next_sibling_index = NONE;

		squad_group_def = squad_group_definition_get(squad_group_index);
		squad_group->parent_index = squad_group_def->parent_index;
	}

	for (short squad_index = 0; squad_index < scenario->ai_squads.count; squad_index++)
	{
		squad = SQUAD_GET(squad_index);
		squad->next_sibling_index = NONE;

		squad_def = squad_definition_get(squad_index);
		squad->parent_index = squad_def->parent_index;
	}

	for (short squad_group_index = 0; squad_group_index < scenario->ai_squad_groups.count; squad_group_index++)
	{
		squad_group = SQUAD_GROUP_GET(squad_group_index);
		unsigned long parents_visited[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_SQUAD_GROUPS_PER_MAP)];
		csmemset(parents_visited, 0, sizeof(parents_visited));

		long parent_index = squad_group->parent_index;
		while (parent_index != NONE)
		{
			short absolute_index = (short)DATUM_INDEX_TO_ABSOLUTE_INDEX(parent_index);
			if (!BIT_VECTOR_TEST_FLAG(parents_visited, absolute_index))
			{
				BIT_VECTOR_SET_FLAG(parents_visited, absolute_index, true);
				squad_group_parent = SQUAD_GROUP_GET(parent_index);
				parent_index = squad_group_parent->parent_index;
			}
			else
			{
				squad_group_definition *squad_group_definition = squad_group_definition_get(squad_group_index);
				error(_error_silent, "AI ERROR: Found loop in parentage chain for squad group %s", squad_group_definition->name);
				error(_error_silent, "Reverting to parent NONE");
				squad_group->parent_index = NONE;
				break;
			}
		}

		if (squad_group->parent_index != NONE)
		{
			squad_group_parent = SQUAD_GROUP_GET(squad_group->parent_index);
			squad_group->parent_index |= squad_group_parent->identifier << SHORT_BITS;
			squad_group_add_group_child(squad_group->parent_index, squad_group_index);
		}
	}

	for (short squad_index = 0; squad_index < scenario->ai_squads.count; squad_index++)
	{
		squad = SQUAD_GET(squad_index);
		if (squad->parent_index != NONE)
		{
			squad_group_parent = SQUAD_GROUP_GET(squad->parent_index);
			squad->parent_index |= squad_group_parent->identifier << SHORT_BITS;
			squad_group_add_leaf_child(squad->parent_index, squad_index);
		}
	}
}

void squads_initialize_for_new_map(void)
{
	scenario *scenario = global_scenario_get();

	data_make_valid(squad_data);
	data_make_valid(squad_group_data);

	for (short squad_index = 0; squad_index < scenario->ai_squads.count; squad_index++)
	{
		squad_definition *squad_definition = TAG_BLOCK_GET_ELEMENT(&scenario->ai_squads, squad_index, struct squad_definition);
		squad_new(squad_definition);
	}

	for (short squad_group_index = 0; squad_group_index < scenario->ai_squad_groups.count; squad_group_index++)
	{
		squad_group_definition *squad_group_definition = TAG_BLOCK_GET_ELEMENT(&scenario->ai_squad_groups, squad_group_index, struct squad_group_definition);
		squad_group_new(squad_group_definition);
	}

	squads_build_hierarchy();
}

void squad_new(squad_definition *squad_definition)
{
	long squad_index = datum_new(squad_data);
	squad_datum *squad = SQUAD_GET(squad_index);

	squad->team_index = squad_definition->team_index;
	squad->first_actor_index = NONE;
	squad->first_vehicle_index = NONE;
	squad->enemy_visible = false;
	squad->enemy_visible_timer = NONE;
	squad->enemy_alive = false;
	squad->enemy_alive_timer = NONE;
	squad->corpse_ignore_time = NONE;
	squad->stand_down = true;
	squad->enemy_traitor = false;
	squad->last_active_time = NONE;
	squad->orders_index = NONE;
	squad->follow_target_unit_index = NONE;
	squad->orders_start_time = NONE;
	squad->last_dynamic_area_update_time = NONE;
	squad->blind = TEST_FLAG(squad_definition->flags, _squad_blind_bit);
	squad->deaf = TEST_FLAG(squad_definition->flags, _squad_deaf_bit);
	squad->parent_index = squad_definition->parent_index;
	squad->next_sibling_index = NONE;
	squad->runtime_structure_bsp_reference_index = NONE;

	match_assert(THIS_FILE, 0x328, squad_definition_get(squad_index) == squad_definition);

	csmemset(squad->style_bitvector, NONE, sizeof(squad->style_bitvector));
}

void squad_group_new(squad_group_definition *squad_group_definition)
{
	long squad_group_index = datum_new(squad_group_data);
	squad_group_datum *squad_group = SQUAD_GROUP_GET(squad_group_index);

	squad_group->first_group_child_index = NONE;
	squad_group->first_leaf_child_index = NONE;
	squad_group->next_sibling_index = NONE;
	squad_group->orders_index = NONE;
	squad_group->current_count = NONE;
	squad_group->original_count = NONE;
	squad_group->enemy_visible = false;
	squad_group->prebattle_living_count = NONE;
	squad_group->current_in_combat_count = NONE;
	squad_group->parent_index = squad_group_definition->parent_index;
	squad_group->next_sibling_index = NONE;
}

void squads_create_for_new_map(void)
{
	squad_iterator iterator;
	squad_iterator_new(&iterator);

	squad_datum *squad;
	while ((squad = squad_iterator_next(&iterator)) != NULL)
	{
		squad_definition *squad_definition = squad_definition_get(iterator.index);
		bool place = TEST_FLAG(squad_definition->flags, _squad_initially_placed_bit);
		if (place)
		{
			squad_create(iterator.index);
		}
	}
}

short squad_placement_find_seat(long vehicle_index, short seat_type, short *num_filled)
{
	short result = NONE;
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	vehicle_definition *vehicle_definition = (struct vehicle_definition *)tag_get(VEHICLE_DEFINITION_TAG, vehicle->definition_index);

	for (short seat_index = 0; seat_index < vehicle_definition->unit.seats.count; seat_index++)
	{
		if (unit_seat_filled(vehicle_index, seat_index))
		{
			if (num_filled != NULL)
			{
				*num_filled += 1;
			}
		}
		else if (result == NONE)
		{
			unit_seat *seat_definition = TAG_BLOCK_GET_ELEMENT(&vehicle_definition->unit.seats, seat_index, unit_seat);
			bool compatible = false;

			if (seat_definition->ai_seat_type != _unit_ai_seat_none)
			{
				switch (seat_type)
				{
				case _ai_placement_seat_preference_default_bit:
					if (seat_definition->ai_seat_type != _unit_ai_seat_small_cargo &&
						seat_definition->ai_seat_type != _unit_ai_seat_small_cargo)
					{
						compatible = true;
					}
					break;
				case _ai_placement_seat_preference_passenger_bit:
					if (seat_definition->ai_seat_type == _unit_ai_seat_passenger)
					{
						compatible = true;
					}
					break;
				case _ai_placement_seat_preference_gunner_bit:
					if (seat_definition->ai_seat_type == _unit_ai_seat_gunner)
					{
						compatible = true;
					}
					break;
				case _ai_placement_seat_preference_driver_bit:
					if (seat_definition->ai_seat_type == _unit_ai_seat_driver)
					{
						compatible = true;
					}
					break;
				case _ai_placement_seat_preference_small_cargo_bit:
					if (seat_definition->ai_seat_type == _unit_ai_seat_small_cargo)
					{
						compatible = true;
					}
					break;
				case _ai_placement_seat_preference_large_cargo_bit:
					if (seat_definition->ai_seat_type == _unit_ai_seat_large_cargo)
					{
						compatible = true;
					}
					break;
				case _ai_placement_seat_preference_no_driver_bit:
				case _ai_placement_seat_preference_no_vehicle_bit:
					match_assert(THIS_FILE, 0x392, false);
					break;
				}
			}

			if (compatible)
			{
				result = seat_index;
				if (num_filled == NULL)
				{
					break;
				}
			}
		}
	}

	return result;
}

long squad_placement_find_vehicle(short vehicle_palette_index, short seat_type, long vehicle_list, short *vehicle_seat_index)
{
	long result = NONE;
	long current_vehicle_index = vehicle_list;
	scenario *scenario = global_scenario_get();

	match_assert(THIS_FILE, 0x3ac, vehicle_seat_index);
	match_assert(THIS_FILE, 0x3ad, seat_type != _ai_placement_seat_preference_no_vehicle_bit);

	if (seat_type == _ai_placement_seat_preference_driver_bit ||
		seat_type == _ai_placement_seat_preference_no_driver_bit)
	{
	}
	else
	{
		long best_vehicle_index = NONE;
		short best_seat_index;
		short best_num_seats_filled = SHORT_MAX;

		if (vehicle_list != NONE)
		{
			scenario_object_palette_entry *palette_entry = TAG_BLOCK_GET_ELEMENT(&scenario->vehicle_palette, vehicle_palette_index, scenario_object_palette_entry);

			while (current_vehicle_index != NONE)
			{
				vehicle_datum *vehicle = vehicle_get(current_vehicle_index);
				if (palette_entry->reference.index == vehicle->definition_index)
				{
					short num_filled = 0;
					short seat_index = squad_placement_find_seat(current_vehicle_index, seat_type, &num_filled);

					if (seat_index != NONE && num_filled < best_num_seats_filled)
					{
						best_num_seats_filled = num_filled;
						best_vehicle_index = current_vehicle_index;
						best_seat_index = seat_index;
						if (num_filled == 0)
						{
							break;
						}
					}
				}
				current_vehicle_index = vehicle->vehicle.next_vehicle_index;
			}

			if (best_vehicle_index != NONE)
			{
				match_assert(THIS_FILE, 0x3db, best_seat_index != NONE);
				result = best_vehicle_index;
				*vehicle_seat_index = best_seat_index;
			}
		}
	}

	return result;
}

void squad_create(long squad_index)
{
	if (ai_globals->ai_initialized_for_map)
	{
		squad_definition *squad_definition = squad_definition_get(squad_index);
		short placement_index;
		short count;

		if (AI_DEBUG_ENABLED(print_placement) && squad_index != NONE)
		{
			console_printf("ai_place %s", squad_definition->name);
		}

		switch (game_difficulty_level_get())
		{
		case _campaign_difficulty_level_easy:
		case _campaign_difficulty_level_normal:
			count = squad_definition->normal_diff_count;
			break;
		case _campaign_difficulty_level_hard:
			count = (squad_definition->normal_diff_count + squad_definition->insane_diff_count) / 2;
			break;
		case _campaign_difficulty_level_impossible:
			count = squad_definition->insane_diff_count;
			break;
		default:
			match_halt(THIS_FILE, 0x40a);
			break;
		}

		if (squad_definition->initial_orders_index >= 0 && squad_definition->initial_orders_index < global_scenario_get()->ai_orders.count)
		{
			squad_change_orders(squad_index, squad_definition->initial_orders_index, true);
		}
		else
		{
			unsigned long parents_visited[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_SQUAD_GROUPS_PER_MAP)];
			csmemset(parents_visited, 0, sizeof(parents_visited));

			long parent_index = squad_definition->parent_index;
			while (parent_index != NONE)
			{
				if (!BIT_VECTOR_TEST_FLAG(parents_visited, DATUM_INDEX_TO_ABSOLUTE_INDEX(parent_index)))
				{
					BIT_VECTOR_SET_FLAG(parents_visited, DATUM_INDEX_TO_ABSOLUTE_INDEX(parent_index), true);
					squad_group_definition *squad_group_definition = squad_group_definition_get(parent_index);

					if (squad_group_definition->initial_orders_index >= 0 && squad_group_definition->initial_orders_index < global_scenario_get()->ai_orders.count)
					{
						squad_change_orders(squad_index, squad_group_definition->initial_orders_index, false);
						break;
					}
					parent_index = squad_group_definition->parent_index;
				}
				else
				{
					error(_error_silent, "AI ERROR: Found loop in parentage chain for squad %s", squad_definition->name);
					break;
				}
			}
		}

		long unused_locations[1];
		long new_vehicle_list = NONE;
		squad_reset_starting_locations((short)squad_index, unused_locations);

		for (placement_index = 0; placement_index < count; placement_index++)
		{
			short starting_location_index = squad_get_actor_starting_location(squad_index, unused_locations);
			actor_starting_location_definition *starting_location = TAG_BLOCK_GET_ELEMENT(&squad_definition->starting_locations, starting_location_index, actor_starting_location_definition);

			long vehicle_palette_index = starting_location->vehicle_type_index;
			if (vehicle_palette_index == NONE)
			{
				vehicle_palette_index = squad_definition->vehicle_type_index;
			}

			long vehicle_index = NONE;
			short seat_index = NONE;

			if (vehicle_palette_index != NONE && starting_location->seat_preference != _ai_placement_seat_preference_no_vehicle_bit)
			{
				vehicle_index = squad_placement_find_vehicle((short)vehicle_palette_index, starting_location->seat_preference, new_vehicle_list, &seat_index);
				if (vehicle_index == NONE)
				{
					scenario_object_palette_entry *palette_entry = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->vehicle_palette, vehicle_palette_index, scenario_object_palette_entry);

					object_placement_data placement_data;
					object_placement_data_new(&placement_data, palette_entry->reference.index, NONE);
					placement_data.position = starting_location->position;
					vector3d_from_angle(&placement_data.forward, starting_location->facing);

					seat_index = NONE;
					vehicle_index = object_new(&placement_data);
					if (vehicle_index != NONE)
					{
						vehicle_datum *vehicle = vehicle_get(vehicle_index);
						vehicle->vehicle.squad_index = squad_index;
						vehicle->vehicle.next_vehicle_index = new_vehicle_list;
						new_vehicle_list = vehicle_index;

						if (starting_location->seat_preference != _ai_placement_seat_preference_no_driver_bit)
						{
							seat_index = squad_placement_find_seat(vehicle_index, starting_location->seat_preference, NULL);
							if (seat_index == NONE)
							{
								error(_error_silent, "AI ERROR: Unable to find valid seat for spawned vehicle for squad %s starting location %i", squad_definition->name, starting_location_index);
							}
						}
					}
				}

				if (vehicle_index == NONE)
				{
					error(_error_silent, "AI ERROR: Unable to find/create a vehicle for squad %s starting location %i", squad_definition->name, starting_location_index);
					break;
				}

				match_assert(THIS_FILE, 0x489, vehicle_get(vehicle_index)->vehicle.squad_index == squad_index);
			}

			if (starting_location->seat_preference != _ai_placement_seat_preference_no_driver_bit)
			{
				long actor_index = squad_place_actor((short)squad_index, starting_location_index);
				if (actor_index != NONE)
				{
					if (vehicle_index != NONE && seat_index != NONE)
					{
						actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
						unit_action_request request;
						request.type = _unit_action_vehicle_enter;
						request.vehicle_enter.vehicle_index = vehicle_index;
						request.vehicle_enter.seat_index = seat_index;

						if (unit_action_submit(actor->meta.unit_index, request))
						{
						}
						else
						{
							error(_error_silent, "AI ERROR: Vehicle entry failed for squad %s starting location %i", squad_definition->name, starting_location_index);
						}
					}
				}
				else
				{
					error(_error_silent, "AI WARNING: Failed to create an actor in squad %s", squad_definition->name);
				}
			}
		}

		if (new_vehicle_list != NONE)
		{
			squad_datum *squad = SQUAD_GET(squad_index);
			long current_vehicle_index = new_vehicle_list;
			while (current_vehicle_index != NONE)
			{
				long vehicle_index = current_vehicle_index;
				vehicle_datum *vehicle = vehicle_get(vehicle_index);
				current_vehicle_index = vehicle->vehicle.next_vehicle_index;
				vehicle->vehicle.next_vehicle_index = squad->first_vehicle_index;
				squad->first_vehicle_index = vehicle_index;
			}
		}

		squad_update_status(squad_index);
		squads_test_activation();
		clumps_update_state();
	}
}

void squad_remove_vehicle(long squad_index, long vehicle_index)
{
	bool found = false;
	squad_datum *squad = SQUAD_GET(squad_index);
	long *next_vehicle_index = &squad->first_vehicle_index;

	while (*next_vehicle_index != NONE)
	{
		vehicle_datum *current_vehicle = vehicle_get(*next_vehicle_index);
		match_assert(THIS_FILE, 0x4de, current_vehicle->vehicle.squad_index == squad_index);

		if (*next_vehicle_index == vehicle_index)
		{
			*next_vehicle_index = current_vehicle->vehicle.next_vehicle_index;
			found = true;
			break;
		}
		next_vehicle_index = &current_vehicle->vehicle.next_vehicle_index;
	}

	if (!found)
	{
		error(_error_silent, "AI WARNING: Unable to find vehicle reference in squad_remove_vehicle");
	}
	else
	{
		vehicle_datum *vehicle = vehicle_get(vehicle_index);
		vehicle->vehicle.squad_index = NONE;
	}
}

void squads_dispose_from_old_map(void)
{
	data_make_invalid(squad_data);
	data_make_invalid(squad_group_data);
}

void squads_dispose(void)
{
}

void squads_update(void)
{
	long current_time = game_time_get();

	if (current_time % SQUAD_ACTIVATION_UPDATE_TICKS == 0)
	{
		squads_update_dirty_status();
		squads_test_activation();
		squad_groups_test_activation();
	}

	if (current_time % SQUAD_STATUS_UPDATE_TICKS == 10)
	{
		squad_groups_update_status();
		squads_update_orders();
	}

	squad_iterator iterator;
	squad_iterator_new(&iterator);
	squad_datum *squad;
	while ((squad = squad_iterator_next(&iterator)) != NULL)
	{
		if ((DATUM_INDEX_TO_ABSOLUTE_INDEX(iterator.index) + current_time) % SQUAD_UPDATE_TICKS == 0 && squad->active)
		{
			squad_update_status(iterator.index);
			squad_update_timers(iterator.index);
			squad_control_actors(iterator.index);
		}
	}
}

void squads_update_dirty_status(void)
{
	squad_iterator iterator;
	squad_iterator_new(&iterator);
	squad_datum *squad;
	while ((squad = squad_iterator_next(&iterator)) != NULL)
	{
		if (squad->status_dirty)
		{
			squad_update_status(iterator.index);
		}
	}
}

void squads_test_activation(void)
{
	structure_bsp *structure_bsp = global_structure_bsp_get();
	unsigned long const *combined_player_pvs = players_get_combined_pvs();

	squad_iterator iterator;
	squad_iterator_new(&iterator);
	squad_datum *squad;
	while ((squad = squad_iterator_next(&iterator)) != NULL)
	{
		bool squad_should_be_active = false;
		squad_definition *squad_definition = squad_definition_get(iterator.index);

		if (squad_get_runtime_structure_bsp_reference_index(iterator.index) == NONE ||
			squad_get_runtime_structure_bsp_reference_index(iterator.index) == global_structure_bsp_index)
		{
			squad_should_be_active |= squad->force_active;
			squad_should_be_active |= game_in_editor();
			squad_should_be_active |= AI_DEBUG_ENABLED(force_all_active);

			if (!squad_should_be_active || squad->last_active_time == NONE)
			{
				squad_update_activation_cluster_bit_vector(iterator.index, true, MAXIMUM_CLUSTERS_PER_STRUCTURE, combined_player_pvs);
			}

			squad_should_be_active |= bit_vector_and(structure_bsp->clusters.count, combined_player_pvs, squad->activation_cluster_bit_vector, NULL);

			if (!squad_should_be_active && squad_valid_orders(squad))
			{
				squad_area_iterator area_iterator;
				squad_area_iterator_new(&area_iterator, (short)iterator.index, false);
				while (squad_area_iterator_next(&area_iterator) != NONE && !squad_should_be_active)
				{
					zone_definition *zone_definition = zone_definition_get(area_iterator.zone_index);
					area_definition *area = TAG_BLOCK_GET_ELEMENT(&zone_definition->areas, area_iterator.area_index, area_definition);
					squad_should_be_active |= bit_vector_and(structure_bsp->clusters.count, combined_player_pvs, area->cluster_occupancy_bitvector, NULL);
				}
			}
		}

		if (squad_should_be_active)
		{
			squad->remain_active_timer = SQUAD_REMAIN_ACTIVE_TICKS;
			if (!squad->active)
			{
				squad_activate(iterator.index);
			}
		}
		else if (squad->active && squad->remain_active_timer > SQUAD_ACTIVATION_UPDATE_TICKS)
		{
			squad->remain_active_timer -= SQUAD_ACTIVATION_UPDATE_TICKS;
		}
		else if (squad->active)
		{
			squad_deactivate(iterator.index);
		}
	}
}

void squad_update_activation_cluster_bit_vector(long squad_index, bool update_actor_dormancy, long bit_vector_size, unsigned long const *active_area)
{
	structure_bsp *structure_bsp = global_structure_bsp_get();
	squad_datum *squad = SQUAD_GET(squad_index);

	match_assert(THIS_FILE, 0x5b7, structure_bsp->clusters.count <= bit_vector_size);

	csmemset(squad->activation_cluster_bit_vector, 0, BIT_VECTOR_SIZE_IN_LONGS(structure_bsp->clusters.count) * sizeof(unsigned long));

	{
		short cluster_index;
		long actor_index = squad->first_actor_index;
		while (actor_index != NONE)
		{
			actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
			bool actor_desires_dormancy = true;

			if (actor->meta.swarm)
			{
				long unit_index = actor->meta.swarm_unit_index;
				while (unit_index != NONE)
				{
					unit_datum *unit = unit_get(unit_index);
					long parent_object_index = object_get_ultimate_parent(unit_index);
					object_datum *parent_object = object_get(parent_object_index);
					cluster_index = parent_object->object.location.cluster_index;

					if (cluster_index != NONE)
					{
						match_assert(THIS_FILE, 0x5d2, (cluster_index >= 0) && (cluster_index < bit_vector_size));

						BIT_VECTOR_SET_FLAG(squad->activation_cluster_bit_vector, cluster_index, true);

						if (active_area != NULL && BIT_VECTOR_TEST_FLAG(active_area, cluster_index))
						{
							actor_desires_dormancy = false;
						}
					}

					unit_index = unit->unit.swarm_next_unit_index;
				}
			}
			else
			{
				long parent_object_index = object_get_ultimate_parent(actor->meta.unit_index);
				object_datum *parent_object = object_get(parent_object_index);
				cluster_index = parent_object->object.location.cluster_index;

				if (cluster_index != NONE)
				{
					match_assert(THIS_FILE, 0x5eb, (cluster_index >= 0) && (cluster_index < bit_vector_size));

					BIT_VECTOR_SET_FLAG(squad->activation_cluster_bit_vector, cluster_index, true);

					if (active_area != NULL && BIT_VECTOR_TEST_FLAG(active_area, cluster_index))
					{
						actor_desires_dormancy = false;
					}
				}
			}

			if (update_actor_dormancy)
			{
				squad_datum *squad = SQUAD_GET(squad_index);
				if (squad->disable_dormant)
				{
					actor_desires_dormancy = false;
				}
				actor->meta.dormant_desire = actor_desires_dormancy;
			}

			actor_index = actor->meta.next_actor_index;
		}
	}
}

void squad_groups_test_activation(void)
{
	squad_group_iterator iterator;
	squad_group_iterator_new(&iterator);
	squad_group_datum *squad_group;
	while ((squad_group = squad_group_iterator_next(&iterator)) != NULL)
	{
		if (squad_group->parent_index == NONE)
		{
			squad_group_test_activation(iterator.index);
		}
	}
}

void squad_group_test_activation(long squad_group_index)
{
	squad_group_datum *squad_group = SQUAD_GROUP_GET(squad_group_index);
	squad_datum *squad;
	bool active = false;

	long child_group_index = squad_group->first_group_child_index;
	while (child_group_index != NONE)
	{
		squad_group_test_activation(child_group_index);
		squad_group_datum *child_group = SQUAD_GROUP_GET(child_group_index);
		active |= child_group->active;
		child_group_index = child_group->next_sibling_index;
	}

	long child_index = squad_group->first_leaf_child_index;
	while (child_index != NONE)
	{
		squad = SQUAD_GET(child_index);
		active |= squad->active;
		child_index = squad->next_sibling_index;
	}

	if (active && !squad_group->active)
	{
		squad_group_activate(squad_group_index);
	}
}

void squad_groups_update_status(void)
{
	squad_group_iterator iterator;
	squad_group_iterator_new(&iterator);
	squad_group_datum *group;
	while ((group = squad_group_iterator_next(&iterator)) != NULL)
	{
		if (group->parent_index == NONE)
		{
			squad_group_update_status(iterator.index);
		}
	}
}

void squad_group_update_status(long squad_group_index)
{
	squad_datum *child_squad;
	squad_group_datum *group = SQUAD_GROUP_GET(squad_group_index);
	bool enemy_visible = false;
	short count = 0;
	short in_combat_count = 0;

	group->original_count = 0;
	real total_strength = 0.0f;

	long child_group_index = group->first_group_child_index;
	while (child_group_index != NONE)
	{
		squad_group_update_status(child_group_index);
		squad_group_datum *child_group = SQUAD_GROUP_GET(child_group_index);

		count += child_group->current_count;
		in_combat_count += child_group->current_in_combat_count;
		enemy_visible |= child_group->enemy_visible;

		group->original_count += child_group->original_count;
		if (child_group->original_count > 0)
		{
			total_strength += (real)child_group->original_count * child_group->current_strength_fraction;
		}

		child_group_index = child_group->next_sibling_index;
	}

	long child_index = group->first_leaf_child_index;
	while (child_index != NONE)
	{
		child_squad = SQUAD_GET(child_index);

		count += child_squad->current_count;
		in_combat_count += child_squad->current_in_combat_count;
		enemy_visible |= child_squad->enemy_visible;

		group->original_count += child_squad->original_count;
		if (child_squad->original_count > 0)
		{
			total_strength += (real)child_squad->original_count * child_squad->current_strength_fraction;
		}

		child_index = child_squad->next_sibling_index;
	}

	if (group->original_count > 0)
	{
		group->current_strength_fraction = total_strength / (real)group->original_count;
	}
	else
	{
		group->current_strength_fraction = 0.0f;
	}

	if ((group->current_in_combat_count == NONE || group->current_in_combat_count == 0) && in_combat_count > 0)
	{
		if (group->current_count == NONE)
		{
			group->prebattle_living_count = count;
		}
		else
		{
			group->prebattle_living_count = group->current_count;
		}
	}

	group->current_count = count;
	group->current_in_combat_count = in_combat_count;
	group->enemy_visible = enemy_visible;
}

void squads_update_orders(void)
{
	squad_group_iterator sg_iterator;
	squad_group_iterator_new(&sg_iterator);
	squad_group_datum *squad_group;
	while ((squad_group = squad_group_iterator_next(&sg_iterator)) != NULL)
	{
		if (squad_group->parent_index == NONE)
		{
			squad_group_update_orders(sg_iterator.index, NONE);
		}
	}

	squad_iterator s_iterator;
	squad_iterator_new(&s_iterator);
	squad_datum *squad;
	while ((squad = squad_iterator_next(&s_iterator)) != NULL)
	{
		if (squad->parent_index == NONE)
		{
			squad_update_orders(s_iterator.index, NONE);
		}
	}
}

void squad_group_update_orders(long squad_group_index, long forced_order_index)
{
	while (squad_group_index != NONE)
	{
		squad_group_datum *group = SQUAD_GROUP_GET(squad_group_index);
		long child_order_index = NONE;
		bool orders_changed = false;

		if (forced_order_index != NONE)
		{
			if (group->orders_locked && group->orders_index != NONE && order_locked(group->orders_index))
			{
			}
			else
			{
				squad_group_change_order(squad_group_index, (short)forced_order_index, false);
				child_order_index = forced_order_index;
				orders_changed = true;
			}
		}

		if (!orders_changed && group->orders_locked && group->orders_index != NONE)
		{
			short new_order_index = order_next_order(NONE, squad_group_index, group->orders_index);

			if (new_order_index != NONE)
			{
				child_order_index = new_order_index;
				squad_group_debug_print_orders(squad_group_index, (short)child_order_index);
				squad_group_change_order(squad_group_index, (short)child_order_index, true);
			}
			else
			{
				child_order_index = NONE;
			}
		}

		if (group->first_group_child_index != NONE)
		{
			squad_group_update_orders(group->first_group_child_index, child_order_index);
		}

		long leaf_index = group->first_leaf_child_index;
		while (leaf_index != NONE)
		{
			squad_datum *child_squad = SQUAD_GET(leaf_index);
			squad_update_orders(leaf_index, child_order_index);
			leaf_index = child_squad->next_sibling_index;
		}

		squad_group_index = group->next_sibling_index;
	}
}

void squad_update_orders(long squad_index, long forced_order_index)
{
	squad_datum *squad = SQUAD_GET(squad_index);
	bool changed = false;

	if (forced_order_index != NONE)
	{
		if (squad->orders_locked && squad->orders_index != NONE && order_locked(squad->orders_index))
		{
		}
		else
		{
			squad_change_orders(squad_index, (short)forced_order_index, false);
			changed = true;
		}
	}

	if (!changed && squad->orders_locked && squad->orders_index != NONE)
	{
		short new_order_index = order_next_order(squad_index, NONE, squad->orders_index);

		if (new_order_index != NONE)
		{
			squad_debug_print_orders(squad_index, new_order_index);
			squad_change_orders(squad_index, new_order_index, true);
		}
	}
}

void squad_group_change_order(long squad_group_index, short order_index, bool locked)
{
	squad_group_datum *squad_group = SQUAD_GROUP_GET(squad_group_index);
	squad_group->orders_index = order_index;
	squad_group->orders_locked = locked;
	squad_group->orders_start_time = game_time_get();

	if (order_index != NONE)
	{
		run_entry_script(DATUM_INDEX_TO_ABSOLUTE_INDEX(squad_group_index) | (_ai_index_squad_group << 30), order_index);
	}
}

void squad_change_orders(long squad_index, short order_index, bool locked)
{
	squad_datum *squad = SQUAD_GET(squad_index);
	squad->orders_index = order_index;
	squad->orders_locked = locked;
	squad->orders_start_time = game_time_get();
	squad->follow_target_unit_index = NONE;

	squad_actor_iterator iterator;
	squad_actor_iterator_new(&iterator, squad_index);
	actor_datum *actor;
	while ((actor = squad_actor_iterator_next(&iterator)) != NULL)
	{
		actor_set_current_firing_position(iterator.index, FP_REF_NONE);
	}

	if (order_index >= 0 && order_index < global_scenario_get()->ai_orders.count)
	{
		orders_definition *orders = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_orders, order_index, orders_definition);

		if (TEST_FLAG(orders->flags, _order_follow_player))
		{
			calculate_dynamic_areas(squad_index, order_index);
		}

		run_entry_script(DATUM_INDEX_TO_ABSOLUTE_INDEX(squad_index), order_index);

		if (orders->style == NONE)
		{
			csmemset(squad->style_bitvector, NONE, sizeof(squad->style_bitvector));
		}
		else if (orders->style >= 0 && orders->style < global_scenario_get()->ai_style_palette.count)
		{
			tag_reference *style_palette_entry = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_style_palette, orders->style, tag_reference);
			if (style_palette_entry->index != NONE)
			{
				style_definition *style = (style_definition *)tag_get(STYLE_DEFINITION_TAG, style_palette_entry->index);
				csmemcpy(squad->style_bitvector, style->behavior_flags, sizeof(squad->style_bitvector));
			}
			else
			{
				error(_error_silent, "Invalid style reference in orders %s", orders->name);
			}
		}
		else
		{
			error(_error_silent, "Invalid style index in orders definition %s", orders->name);
		}

		if (orders->force_combat_status > 0)
		{
			squad_actor_iterator_new(&iterator, squad_index);
			while ((actor = squad_actor_iterator_next(&iterator)) != NULL)
			{
				actor_force_combat_status(iterator.index, orders->force_combat_status - 1);
			}

			long last_clump_index = NONE;
			squad_actor_iterator_new(&iterator, squad_index);
			while ((actor = squad_actor_iterator_next(&iterator)) != NULL)
			{
				if (actor->meta.clump_index != NONE && actor->meta.clump_index != last_clump_index)
				{
					clump_reset_state(actor->meta.clump_index);
					clump_update_state(actor->meta.clump_index);
					last_clump_index = actor->meta.clump_index;
				}
			}
		}
	}
	else
	{
		csmemcpy(squad->style_bitvector, style_all, sizeof(squad->style_bitvector));
	}
}

void hierarchical_set_orders_helper(long squad_group_index, short order_index, bool root)
{
	squad_group_datum *squad_group = SQUAD_GROUP_GET(squad_group_index);
	bool locked = false;

	if (!root && squad_group->orders_locked)
	{
		orders_definition *orders = squad_group_get_orders(squad_group);
		if (orders != NULL)
		{
			locked = TEST_FLAG(orders->flags, _order_locked);
		}
	}

	if (!locked)
	{
		squad_group_change_order(squad_group_index, order_index, root);

		long cur_index = squad_group->first_group_child_index;
		while (cur_index != NONE)
		{
			hierarchical_set_orders_helper(cur_index, order_index, false);
			squad_group_datum *child_group = SQUAD_GROUP_GET(cur_index);
			cur_index = child_group->next_sibling_index;
		}

		long child_index = squad_group->first_leaf_child_index;
		while (child_index != NONE)
		{
			locked = false;
			squad_datum *child_squad = SQUAD_GET(child_index);
			orders_definition *orders = squad_get_orders(child_squad);
			if (orders == NULL || !TEST_FLAG(orders->flags, _order_locked))
			{
				squad_change_orders(child_index, order_index, false);
			}
			child_index = child_squad->next_sibling_index;
		}
	}
}

void hierarchical_set_orders(long squad_group_index, short order_index)
{
	hierarchical_set_orders_helper(squad_group_index, order_index, true);
}

bool squad_valid_orders(squad_datum *squad)
{
	return squad->orders_index != NONE;
}

bool squad_group_valid_orders(squad_group_datum *squad_group)
{
	return squad_group->orders_index != NONE;
}

orders_definition *squad_group_get_orders(squad_group_datum *squad_group)
{
	if (squad_group_valid_orders(squad_group))
	{
		return TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_orders, squad_group->orders_index, orders_definition);
	}
	return NULL;
}

orders_definition *squad_get_orders(squad_datum *squad)
{
	if (squad_valid_orders(squad))
	{
		return TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_orders, squad->orders_index, orders_definition);
	}
	return NULL;
}

void squad_update_status(long squad_index)
{
	squad_datum *squad = SQUAD_GET(squad_index);
	bool non_traitors_visible = false;
	bool anyone_in_combat = false;
	bool running_post_combat = false;
	bool had_visible_enemies = false;
	bool been_in_combat = false;
	bool continue_fighting = false;

	squad->enemy_alive = false;
	squad->enemy_visible = false;
	squad->current_fighting_count = 0;
	squad->current_in_combat_count = 0;
	squad->current_swarm_count = 0;
	squad->current_count = 0;
	squad->current_strength_fraction = 0.0f;

	{
		squad_actor_iterator iterator;
		actor_datum *actor;

		squad_actor_iterator_new(&iterator, squad_index);
		while ((actor = squad_actor_iterator_next(&iterator)) != NULL)
		{
			real strength = 0.0f;
			short count;

			if (actor->meta.unit_index != NONE)
			{
				unit_datum *unit = unit_get(actor->meta.unit_index);
				strength = unit->object.body_vitality;
				count = 1;
			}
			else
			{
				strength = ((real)actor->meta.swarm_unit_count / (real)actor->meta.swarm_original_unit_count);
				count = actor->meta.swarm_unit_count;
			}

			squad->current_count += count;
			squad->current_swarm_count += count * actor->meta.swarm;
			squad->current_strength_fraction += strength;
			squad->current_in_combat_count += count * actor_in_combat(iterator.index);
			squad->current_fighting_count += count * actor_is_fighting(iterator.index);

			if (actor->target.target_prop_index != NONE)
			{
				prop_ref_datum *target_pref = prop_ref_get(actor->target.target_prop_index);
				prop_state *state = prop_state_get(target_pref);

				squad->enemy_target = true;

				if (!game_team_is_ally(actor->meta.team_index, prop_get(target_pref->prop_index)->team_index))
				{
					non_traitors_visible = true;
				}

				if (actor_in_combat(iterator.index))
				{
					anyone_in_combat = true;
				}

				if (actor->state.had_visible_enemy)
				{
					had_visible_enemies = true;
				}

				if (actor->state.been_in_combat)
				{
					been_in_combat = true;
				}

				if (actor->state.combat_status >= _actor_combat_status_visible)
				{
					squad->enemy_visible = true;
					squad->enemy_alive = true;
				}
				else if (prop_acknowledged(target_pref) && !state->dead)
				{
					squad->enemy_alive = true;
				}
				else
				{
					unit_datum *unit = unit_get(target_pref->object_index);
					if (!TEST_FLAG(unit->object.damage_flags, _object_dead_bit))
					{
						squad->enemy_alive = true;
					}
				}
			}
		}
	}

	if (non_traitors_visible)
	{
		squad->enemy_traitor = false;
	}

	continue_fighting = false;

	if (squad->enemy_visible || (squad->enemy_visible_timer != NONE && squad->enemy_visible_timer < 2 * TICKS_PER_SECOND))
	{
		continue_fighting = true;
	}
	else if ((squad->enemy_alive || (squad->enemy_alive_timer != NONE && squad->enemy_alive_timer < 2 * TICKS_PER_SECOND)) &&
		squad->enemy_visible_timer != NONE &&
		squad->enemy_visible_timer < 15 * TICKS_PER_SECOND)
	{
		continue_fighting = true;
	}

	if (continue_fighting)
	{
		squad->stand_down = false;
		squad->post_combat = false;
	}
	else if (squad->stand_down)
	{
		squad->post_combat = false;
		squad->prebattle_living_count = squad->current_count;
		squad->corpse_ignore_time = game_time_get();
		squad->enemies_defeated = 0;

		if (!squad->enemy_target)
		{
			match_assert(THIS_FILE, 0x8e1, !squad->enemy_visible && !squad->enemy_alive);

			squad->enemy_visible_timer = NONE;
			squad->enemy_alive_timer = NONE;
		}
	}
	else if (squad->post_combat)
	{
		squad->post_combat_delay = !running_post_combat;

		if (squad->post_combat_delay_timer == 0)
		{
			squad_stand_down(squad_index);
		}
	}
	else if (!had_visible_enemies || !been_in_combat)
	{
		squad_stand_down(squad_index);
	}
	else
	{
		squad_post_combat(squad_index);
	}

	if (squad->original_count > 0)
	{
		squad->current_strength_fraction = MAX(0.0f, squad->current_strength_fraction / (real)squad->original_count);
	}

	squad->status_dirty = false;

	{
		squad_actor_iterator iterator;
		squad_actor_iterator_new(&iterator, squad_index);
		squad->mean_position = *global_origin3d;

		actor_datum *actor;
		while ((actor = squad_actor_iterator_next(&iterator)) != NULL)
		{
			add_vectors3d((real_vector3d *)&actor->input.position.body_position, (real_vector3d *)&squad->mean_position, (real_vector3d *)&squad->mean_position);
		}
		/* an original bug: multiplied by the count, not divided; only right for a squad of one */
		scale_vector3d((real_vector3d *)&squad->mean_position, (real)squad->current_count, (real_vector3d *)&squad->mean_position);
	}

	if (squad_valid_orders(squad))
	{
		orders_definition *orders = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_orders, squad->orders_index, orders_definition);

		if (TEST_FLAG(orders->flags, _order_follow_player) ||
			(TEST_FLAG(orders->flags, _order_follow_squad) && orders->follow_squad_index != NONE))
		{
			if (squad->last_dynamic_area_update_time == NONE ||
				squad->last_dynamic_area_update_time + 2 * TICKS_PER_SECOND < game_time_get())
			{
				calculate_dynamic_areas(squad_index, squad->orders_index);
			}
		}
	}
}

void squad_stand_down(long squad_index)
{
	squad_datum *squad = SQUAD_GET(squad_index);
	match_assert(THIS_FILE, 0x932, !squad->enemy_visible);

	squad->stand_down = true;
	squad->enemies_defeated = 0;
	squad_clear_pursuit(squad_index);
}

static void squad_post_combat(long squad_index)
{
	squad_datum *squad = SQUAD_GET(squad_index);

	squad->post_combat = true;
	squad->post_combat_delay = false;
	squad->post_combat_delay_timer = SQUAD_POST_COMBAT_DELAY_TICKS;
	squad->enemies_defeated = 0;
}

static void squad_update_timers(long squad_index)
{
	squad_datum *squad = SQUAD_GET(squad_index);

	if (squad->enemy_visible)
	{
		squad->enemy_visible_timer = 0;
	}
	else if (squad->enemy_visible_timer != NONE)
	{
		squad->enemy_visible_timer += SQUAD_UPDATE_TICKS;
	}

	if (squad->enemy_alive)
	{
		squad->enemy_alive_timer = 0;
	}
	else if (squad->enemy_alive_timer != NONE)
	{
		squad->enemy_alive_timer += SQUAD_UPDATE_TICKS;
	}

	if (squad->post_combat && squad->post_combat_delay)
	{
		if (squad->post_combat_delay_timer > SQUAD_UPDATE_TICKS)
		{
			squad->post_combat_delay_timer -= SQUAD_UPDATE_TICKS;
		}
		else
		{
			squad->post_combat_delay_timer = 0;
		}
	}
}

void squad_control_actors(long squad_index)
{
	squad_datum *squad = SQUAD_GET(squad_index);
	squad_actor_iterator iterator;
	actor_datum *actor;

	squad_actor_iterator_new(&iterator, squad_index);
	while ((actor = squad_actor_iterator_next(&iterator)) != NULL)
	{
		actor->external_orders.stand_down = squad->stand_down;
		actor->external_orders.playfighting = squad->playfighting;
	}

	squads_update_dirty_status();
}

static long squad_place_actor(short squad_index, short starting_location_index)
{
	long res = NONE;

	if (starting_location_index != NONE)
	{
		scenario *scenario = global_scenario_get();
		squad_definition *squad_definition = squad_definition_get(squad_index);
		actor_starting_location_definition *starting_location = TAG_BLOCK_GET_ELEMENT(&squad_definition->starting_locations, starting_location_index, actor_starting_location_definition);
		short character_palette_index;

		if (starting_location->character_palette_index != NONE)
		{
			character_palette_index = starting_location->character_palette_index;
		}
		else
		{
			character_palette_index = squad_definition->character_palette_index;
		}

		if (character_palette_index < 0 || character_palette_index >= scenario->ai_character_palette.count)
		{
			error(_error_silent, "AI WARNING: cannot spawn actors in %s because the actor variant specified for this squad is NONE or invalid", squad_definition->name);
		}
		else
		{
			tag_reference *palette_entry = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_character_palette, character_palette_index, tag_reference);

			if (palette_entry->index != NONE)
			{
				bool is_major = false;
				character_definition *character_definition = (struct character_definition *)tag_get(CHARACTER_DEFINITION_TAG, palette_entry->index);

				if (character_definition->major_character_reference.index != NONE)
				{
					bool random_major = false;
					real random_upgrade_chance = 0.0f;

					ai_get_major_upgrade_chance(squad_definition->major_upgrade, &is_major, &random_major, &random_upgrade_chance);

					if (random_major)
					{
						is_major = squad_consider_major_upgrade(squad_index, random_upgrade_chance);
					}
				}

				long actor_index = actor_place(palette_entry->index, squad_index, starting_location, is_major);
				if (actor_index != NONE)
				{
					actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
					actor->meta.starting_location_name = starting_location->name.m_id;
					res = actor_index;
				}
			}
		}
	}

	return res;
}

bool squad_consider_major_upgrade(short squad_index, real upgrade_chance)
{
	squad_datum *squad = SQUAD_GET(squad_index);
	real global_offset = -ai_globals->major_upgrade_error / 3.0f;
	real squad_offset = -squad->major_upgrade_error / 1.0f;
	real current_adjustment = (fabs(global_offset) > fabs(squad_offset)) ? global_offset : squad_offset;
	real random_val = _real_random(get_global_random_seed_address(), THIS_FILE, 0xa17);
	bool upgrade = random_val < upgrade_chance + current_adjustment;
	real upgrade_error = (real)upgrade - upgrade_chance;

	squad->major_upgrade_error += upgrade_error;
	ai_globals->major_upgrade_error += upgrade_error;

	if (AI_DEBUG_ENABLED(print_major_upgrade))
	{
		console_printf(csprintf(
			temporary,
			"%s major upgrade chance %.2f: %s (g %.2f s %.2f -> chance %.2f rand %.2f err %.2f)",
			squad_definition_get(squad_index)->name,
			upgrade_chance,
			upgrade ? "YES" : "NO",
			global_offset,
			squad_offset,
			upgrade_chance + current_adjustment,
			random_val,
			upgrade_error));
		error(_error_silent, "%s", temporary);
	}

	return upgrade;
}

static short squad_get_actor_starting_location(long squad_index, long *unused_locations)
{
	short result = NONE;
	squad_definition *squad_definition = squad_definition_get(squad_index);
	short highest_preference_type = NONE;
	short num_highest_preference_types = 0;
	short unused_count = 0;

	for (short starting_location_index = 0; starting_location_index < squad_definition->starting_locations.count; starting_location_index++)
	{
		if (BIT_VECTOR_TEST_FLAG(unused_locations, starting_location_index))
		{
			actor_starting_location_definition *starting_location = TAG_BLOCK_GET_ELEMENT(&squad_definition->starting_locations, starting_location_index, actor_starting_location_definition);
			unused_count++;

			if (starting_location->seat_preference > highest_preference_type)
			{
				highest_preference_type = starting_location->seat_preference;
				num_highest_preference_types = 1;
			}
			else if (starting_location->seat_preference == highest_preference_type)
			{
				num_highest_preference_types++;
			}
		}
	}

	if (unused_count == 0 && squad_definition->starting_locations.count > 0)
	{
		csmemset(unused_locations, NONE, BIT_VECTOR_SIZE_IN_LONGS(squad_definition->starting_locations.count) * sizeof(unsigned long));
		return squad_get_actor_starting_location(squad_index, unused_locations);
	}
	else if (num_highest_preference_types == 0)
	{
	}
	else
	{
		short chosen_index;
		if (num_highest_preference_types > 1)
		{
			chosen_index = _random_range(get_global_random_seed_address(), THIS_FILE, 0xa5e, 0, num_highest_preference_types);
		}
		else
		{
			match_assert(THIS_FILE, 0xa62, num_highest_preference_types == 1);
			chosen_index = 0;
		}

		short priority_index = 0;
		for (short starting_location_index = 0; starting_location_index < squad_definition->starting_locations.count; starting_location_index++)
		{
			if (BIT_VECTOR_TEST_FLAG(unused_locations, starting_location_index))
			{
				actor_starting_location_definition *starting_location = TAG_BLOCK_GET_ELEMENT(&squad_definition->starting_locations, starting_location_index, actor_starting_location_definition);
				if (starting_location->seat_preference == highest_preference_type)
				{
					if (priority_index == chosen_index)
					{
						result = starting_location_index;
						BIT_VECTOR_SET_FLAG(unused_locations, result, false);
						break;
					}
					priority_index++;
				}
			}
		}
	}

	return result;
}

static void squad_reset_starting_locations(short squad_index, long *unused_locations)
{
	squad_definition *squad_definition = squad_definition_get(squad_index);
	csmemset(unused_locations, NONE, BIT_VECTOR_SIZE_IN_LONGS(squad_definition->starting_locations.count) * sizeof(unsigned long));
}

bool squad_force_activate(long squad_index)
{
	squad_datum *squad = SQUAD_GET(squad_index);
	squad->remain_active_timer = SQUAD_REMAIN_ACTIVE_TICKS;
	return squad_activate(squad_index);
}

static bool squad_activate(long squad_index)
{
	squad_datum *squad = SQUAD_GET(squad_index);

	if (squad_get_runtime_structure_bsp_reference_index(squad_index) == global_structure_bsp_index)
	{
		if (!squad->active)
		{
			squad_actor_iterator iterator;
			squad_actor_iterator_new(&iterator, squad_index);
			actor_datum *actor;
			while ((actor = squad_actor_iterator_next(&iterator)) != NULL)
			{
				actor_set_active(iterator.index, true);
			}
		}

		squad->last_active_time = game_time_get();
		squad->active = true;
	}
	else
	{
		error(_error_silent, "WARNING: Trying to activate a squad in the wrong BSP!");
	}

	return squad->active;
}

void squad_force_deactivate(long squad_index)
{
	squad_datum *squad = SQUAD_GET(squad_index);
	squad->remain_active_timer = 0;
	squad_deactivate(squad_index);
}

static void squad_deactivate(long squad_index)
{
	squad_datum *squad = SQUAD_GET(squad_index);
	squad->active = false;
	squad_clear_pursuit(squad_index);

	squad_actor_iterator iterator;
	squad_actor_iterator_new(&iterator, squad_index);
	actor_datum *actor;
	while ((actor = squad_actor_iterator_next(&iterator)) != NULL)
	{
		if (actor->meta.active)
		{
			actor_set_active(iterator.index, false);
		}
		actor_verify_activation(iterator.index);
	}
}

static void squad_group_activate(long squad_group_index)
{
	squad_group_datum *squad_group = SQUAD_GROUP_GET(squad_group_index);
	squad_group->active = true;
}

static void squad_clear_pursuit(long squad_index)
{
}

void squad_attach_actor(long actor_index, short squad_index, bool has_previous_team)
{
	if (ai_globals->ai_initialized_for_map)
	{
		actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
		squad_datum *squad = SQUAD_GET(squad_index);

		match_assert(THIS_FILE, 0xb0d, actor->meta.squad_index==NONE);

		actor->meta.target_squad_index = NONE;
		actor->meta.next_actor_index = squad->first_actor_index;
		squad->first_actor_index = actor_index;
		actor->meta.squad_index = squad_index;
		actor->meta.active = squad->active;

		if (actor->meta.team_index != squad->team_index)
		{
			if (has_previous_team)
			{
				/* it keeps the team it had */
			}
			else
			{
				actor_set_team(actor_index, squad->team_index);
			}
		}

		squad->original_count = squad->original_count + 1;
		squad->status_dirty = true;
	}
}

void squad_detach_actor(long actor_index, bool died)
{
	if (ai_globals->ai_initialized_for_map)
	{
		actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
		long squad_index = actor->meta.squad_index;

		if (squad_index != NONE)
		{
			squad_datum *squad = SQUAD_GET(squad_index);
			long *actor_index_reference;

			for (actor_index_reference = &squad->first_actor_index;
				*actor_index_reference != actor_index;
				actor_index_reference = &(DATUM_GET(actor_data, *actor_index_reference, actor_datum))->meta.next_actor_index)
			{
				match_assert(THIS_FILE, 0xb47, *actor_index_reference!=NONE);
			}

			*actor_index_reference = actor->meta.next_actor_index;

			if (!died)
			{
				match_assert(THIS_FILE, 0xb51, squad->original_count > 0);
				squad->original_count = squad->original_count - 1;
			}

			actor->meta.next_actor_index = NONE;
			actor->meta.squad_index = NONE;
			squad->status_dirty = true;
		}
	}
}

void squadless_attach_actor(long actor_index)
{
	if (ai_globals->ai_initialized_for_map)
	{
		actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
		match_assert(THIS_FILE, 0xb69, actor->meta.squad_index==NONE);
		match_assert(THIS_FILE, 0xb6a, !actor->meta.squadless);

		actor->meta.next_actor_index = ai_globals->first_squadless_actor_index;
		ai_globals->first_squadless_actor_index = actor_index;
		actor->meta.squadless = true;
		actor->meta.squadless_active_timer = actor->meta.active ? 3 * TICKS_PER_SECOND : 0;
		actor_flush_position_indices(actor_index);
	}
}

void squadless_detach_actor(long actor_index)
{
	if (ai_globals->ai_initialized_for_map)
	{
		actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
		match_assert(THIS_FILE, 0xb82, actor->meta.squadless);
		match_assert(THIS_FILE, 0xb83, actor->meta.squad_index == NONE);

		long *actor_index_reference;
		for (actor_index_reference = &ai_globals->first_squadless_actor_index;
			*actor_index_reference != actor_index;
			actor_index_reference = &(DATUM_GET(actor_data, *actor_index_reference, actor_datum))->meta.next_actor_index)
		{
			match_assert(THIS_FILE, 0xb8e, *actor_index_reference!=NONE);
		}

		*actor_index_reference = actor->meta.next_actor_index;
		actor->meta.squadless = false;
		actor->meta.next_actor_index = NONE;
		actor->meta.force_active = false;
	}
}

void squad_load_in_squad(long child_squad_index, long parent_squad_index)
{
	if (child_squad_index == NONE || parent_squad_index == NONE)
	{
		return;
	}

	squad_datum *child_squad = SQUAD_GET(child_squad_index);
	squad_datum *parent_squad = SQUAD_GET(parent_squad_index);

	long child_vehicle_index = child_squad->first_vehicle_index;
	while (child_vehicle_index != NONE)
	{
		vehicle_datum *child_vehicle = vehicle_get(child_vehicle_index);

		long parent_vehicle_index = parent_squad->first_vehicle_index;
		while (parent_vehicle_index != NONE)
		{
			vehicle_datum *parent_vehicle = vehicle_get(parent_vehicle_index);
			vehicle_definition *parent_vehicle_definition = (vehicle_definition *)tag_get(VEHICLE_DEFINITION_TAG, parent_vehicle->definition_index);
			short seat_type = (parent_vehicle_definition->vehicle.vehicle_size != 0) ? _ai_placement_seat_preference_large_cargo_bit : _ai_placement_seat_preference_small_cargo_bit;
			short seat_index = squad_placement_find_seat(parent_vehicle_index, seat_type, NULL);

			if (seat_index != NONE)
			{
				unit_action_request request;
				request.type = _unit_action_vehicle_enter;
				request.vehicle_enter.vehicle_index = parent_vehicle_index;
				request.vehicle_enter.seat_index = seat_index;
				if (unit_action_submit(child_vehicle_index, request))
				{
					break;
				}
			}
			parent_vehicle_index = parent_vehicle->vehicle.next_vehicle_index;
		}
		child_vehicle_index = child_vehicle->vehicle.next_vehicle_index;
	}

	squad_actor_iterator iterator;
	squad_actor_iterator_new(&iterator, child_squad_index);
	actor_datum *actor;
	while ((actor = squad_actor_iterator_next(&iterator)) != NULL)
	{
		unit_datum *actor_unit = unit_get(actor->meta.unit_index);
		if (actor_unit->object.parent_object_index != NONE)
		{
			unit_datum *parent_object = (unit_datum *)object_get(actor_unit->object.parent_object_index);
			if (parent_object->object.type == _object_type_vehicle)
			{
				vehicle_datum *parent_vehicle = (vehicle_datum *)parent_object;
				if (parent_vehicle->vehicle.squad_index == child_squad_index)
				{
				}
				else
				{
					unit_action_submit(actor->meta.unit_index, _unit_action_vehicle_exit_immediate);
				}
			}
		}

		if (actor_unit->object.parent_object_index == NONE)
		{
			long parent_vehicle_index = parent_squad->first_vehicle_index;
			while (parent_vehicle_index != NONE)
			{
				vehicle_datum *parent_vehicle = vehicle_get(parent_vehicle_index);
				short seat_index = squad_placement_find_seat(parent_vehicle_index, _ai_placement_seat_preference_default_bit, NULL);

				if (seat_index != NONE)
				{
					unit_action_request request;
					request.type = _unit_action_vehicle_enter;
					request.vehicle_enter.vehicle_index = parent_vehicle_index;
					request.vehicle_enter.seat_index = seat_index;
					if (unit_action_submit(actor->meta.unit_index, request))
					{
						break;
					}
				}
				parent_vehicle_index = parent_vehicle->vehicle.next_vehicle_index;
			}
		}
	}
}

void squad_timer_expire(long squad_index)
{
	error(_error_silent, "Squad_timer_expire not implemented");
}

short squad_get_runtime_structure_bsp_reference_index(long squad_index)
{
	squad_datum *squad = SQUAD_GET(squad_index);
	return squad->runtime_structure_bsp_reference_index;
}

bool squad_runtime_within_structure_bsp(long squad_index, structure_bsp *structure_bsp)
{
	bool success = true;
	squad_actor_iterator iterator;
	squad_actor_iterator_new(&iterator, squad_index);

	actor_datum *actor;
	while ((actor = squad_actor_iterator_next(&iterator)) != NULL)
	{
		real_point3d position;
		object_get_origin(actor->meta.unit_index, &position);
		point_from_line3d(&position, global_up3d, 0.05f, &position);

		if (small_bsp3d_test_point(
			&(TAG_BLOCK_GET_ELEMENT(&structure_bsp->collision_bsp, 0, collision_bsp))->bsp3d,
			0,
			&position) != NONE)
		{
			success = true;
			break;
		}
	}

	return success;
}

void squad_set_runtime_structure_bsp_reference_index(long squad_index, short bsp_index)
{
	squad_datum *squad = SQUAD_GET(squad_index);
	squad->runtime_structure_bsp_reference_index = bsp_index;
}

bool squad_starting_within_structure_bsp(long squad_index, structure_bsp *structure_bsp)
{
	real_point3d position;
	bool result = true;
	squad_definition *squad_def = squad_definition_get(squad_index);

	for (short starting_location_index = 0; starting_location_index < squad_def->starting_locations.count; starting_location_index++)
	{
		actor_starting_location_definition *starting_location = TAG_BLOCK_GET_ELEMENT(&squad_def->starting_locations, starting_location_index, actor_starting_location_definition);

		point_from_line3d(&starting_location->position, global_up3d, 0.05f, &position);

		if (small_bsp3d_test_point(
			&(TAG_BLOCK_GET_ELEMENT(&structure_bsp->collision_bsp, 0, collision_bsp))->bsp3d,
			0,
			&position) == NONE)
		{
			result = false;
			break;
		}
	}

	return result;
}

void squads_unit_died(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);

	if (unit->object.owner_team_index != NONE)
	{
		squad_iterator iterator;
		squad_datum *squad;

		squad_iterator_new(&iterator);
		while ((squad = squad_iterator_next(&iterator)) != NULL)
		{
			if (game_team_is_enemy(squad->team_index, unit->object.owner_team_index) &&
				squad->enemy_target &&
				!squad->stand_down &&
				!squad->post_combat)
			{
				squad->enemies_defeated += 1;
			}
		}
	}
}

void calculate_dynamic_areas(long squad_index, long order_index)
{
	squad_datum *squad = SQUAD_GET(squad_index);
	orders_definition *orders = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_orders, order_index, orders_definition);
	real nearest = REAL_MAX;

	if (TEST_FLAG(orders->flags, _order_follow_player))
	{
		long unit_index = NONE;
		c_data_iterator<player_datum> player_iterator;
		player_iterator.begin(player_data);
		real_point3d unit_position;
		while (player_iterator.next())
		{
			player_datum *player = player_iterator.get_datum();
			if (player->unit_index != NONE)
			{
				object_get_origin(player->unit_index, &unit_position);
				real distance = distance3d(&unit_position, &squad->mean_position);
				/* an original bug: nearest is never updated, so the squad follows the last player, not the nearest */
				if (distance < nearest)
				{
					unit_index = player->unit_index;
				}
			}
		}
		squad->follow_target_unit_index = unit_index;
	}

	if (squad->follow_target_unit_index != NONE)
	{
		zone_area_ref nearest_area = ZONE_AREA_REF_NONE;
		real nearest_distance = REAL_MAX;
		real_point3d object_position;

		squad->num_dynamic_areas = 0;
		object_get_origin(squad->follow_target_unit_index, &object_position);

		if (orders->area_set.count > 0)
		{
			for (short area_ref_index = 0; area_ref_index < orders->area_set.count && squad->num_dynamic_areas < MAXIMUM_DYNAMIC_AREAS_PER_SQUAD; area_ref_index++)
			{
				orders_area_reference_definition *area_ref = TAG_BLOCK_GET_ELEMENT(&orders->area_set, area_ref_index, orders_area_reference_definition);
				zone_definition *zone = zone_definition_get(area_ref->zone_index);
				area_definition *area = TAG_BLOCK_GET_ELEMENT(&zone->areas, area_ref->area_index, area_definition);
				real distance = distance3d(&area->mean_point, &object_position);

				if (distance < orders->follow_radius + area->std_dev)
				{
					squad->current_areas[squad->num_dynamic_areas].zone_index = area_ref->zone_index;
					squad->current_areas[squad->num_dynamic_areas].area_index = area_ref->area_index;
					squad->num_dynamic_areas++;
				}
				else if (distance < nearest_distance)
				{
					nearest_distance = distance;
					nearest_area.area_index = area_ref->area_index;
					nearest_area.zone_index = area_ref->zone_index;
				}
			}
		}
		else
		{
			squad_definition *squad_definition = squad_definition_get(squad_index);
			zone_definition *zone = zone_definition_get(squad_definition->initial_zone_index);
			for (short area_index = 0; area_index < zone->areas.count && squad->num_dynamic_areas < MAXIMUM_DYNAMIC_AREAS_PER_SQUAD; area_index++)
			{
				area_definition *area = TAG_BLOCK_GET_ELEMENT(&zone->areas, area_index, area_definition);
				real distance = distance3d(&area->mean_point, &object_position);
				if (distance < orders->follow_radius + area->std_dev)
				{
					squad->current_areas[squad->num_dynamic_areas].zone_index = squad_definition->initial_zone_index;
					squad->current_areas[squad->num_dynamic_areas].area_index = area_index;
					squad->num_dynamic_areas++;
				}
				else if (distance < nearest_distance)
				{
					nearest_distance = distance;
					nearest_area.zone_index = squad_definition->initial_zone_index;
					nearest_area.area_index = area_index;
				}
			}
		}

		if (squad->num_dynamic_areas == 0 && ZONE_AREA_REF_RAW(nearest_area) != ZONE_AREA_REF_RAW(ZONE_AREA_REF_NONE))
		{
			squad->current_areas[0] = nearest_area;
			squad->num_dynamic_areas = 1;
		}

		{
			squad_actor_iterator iterator;
			squad_actor_iterator_new(&iterator, squad_index);
			actor_datum *actor;
			while ((actor = squad_actor_iterator_next(&iterator)) != NULL)
			{
				firing_position_ref current_position_index = actor->firing_positions.current_position_index;
				bool in_dynamic_area = false;

				if (!fp_ref_equals(current_position_index, FP_REF_NONE))
				{
					zone_definition *zone_def = zone_definition_get(current_position_index.source_index);
					firing_position_definition *current_position = TAG_BLOCK_GET_ELEMENT(&zone_def->firing_points, current_position_index.firing_position_index, firing_position_definition);
					for (short dynamic_area_index = 0; dynamic_area_index < squad->num_dynamic_areas; dynamic_area_index++)
					{
						if (squad->current_areas[dynamic_area_index].zone_index == current_position_index.source_index &&
							squad->current_areas[dynamic_area_index].area_index == current_position->area_index)
						{
							in_dynamic_area = true;
							break;
						}
					}
				}

				if (!in_dynamic_area)
				{
					actor_set_current_firing_position(iterator.index, FP_REF_NONE);
				}
			}
		}
	}

	squad->last_dynamic_area_update_time = (short)game_time_get();
}

void squad_iterator_new(squad_iterator *iterator)
{
	if (ai_globals->ai_initialized_for_map)
	{
		iterator->iterator.begin(squad_data);
	}
}

squad_datum *squad_iterator_next(squad_iterator *iterator)
{
	squad_datum *squad = NULL;
	if (ai_globals->ai_initialized_for_map)
	{
		if (iterator->iterator.next())
		{
			squad = iterator->iterator.get_datum();
		}
		iterator->index = iterator->iterator.get_index();
	}
	return squad;
}

void squad_actor_iterator_new(squad_actor_iterator *iterator, long squad_index)
{
	if (ai_globals->ai_initialized_for_map)
	{
		iterator->squad_index = squad_index;
		iterator->index = NONE;
		if (squad_index == NONE)
		{
			iterator->next_index = ai_globals->first_squadless_actor_index;
		}
		else
		{
			squad_datum *squad = SQUAD_GET(squad_index);
			iterator->next_index = squad->first_actor_index;
		}
	}
}

actor_datum *squad_actor_iterator_next(squad_actor_iterator *iterator)
{
	actor_datum *actor = NULL;
	if (ai_globals->ai_initialized_for_map)
	{
		if (iterator->next_index != NONE)
		{
			actor = DATUM_GET(actor_data, iterator->next_index, actor_datum);
			iterator->index = iterator->next_index;
			iterator->next_index = actor->meta.next_actor_index;
		}
	}
	return actor;
}

void squad_group_iterator_new(squad_group_iterator *iterator)
{
	if (ai_globals->ai_initialized_for_map)
	{
		iterator->iterator.begin(squad_group_data);
	}
}

squad_group_datum *squad_group_iterator_next(squad_group_iterator *iterator)
{
	squad_group_datum *squad_group = NULL;
	if (ai_globals->ai_initialized_for_map)
	{
		if (iterator->iterator.next())
		{
			squad_group = iterator->iterator.get_datum();
		}
		iterator->index = iterator->iterator.get_index();
	}
	return squad_group;
}

void squad_group_squad_iterator_new(squad_group_squad_iterator *iterator, long squad_group_index)
{
	squad_group_datum *group = SQUAD_GROUP_GET(squad_group_index);

	iterator->cur_group = group;
	iterator->root_group = group;
	iterator->last_squad_index = NONE;
	iterator->squad_index = NONE;

	long next_group_index = group->first_group_child_index;
	while (next_group_index != NONE)
	{
		iterator->cur_group = SQUAD_GROUP_GET(next_group_index);
		next_group_index = iterator->cur_group->first_group_child_index;
	}

	iterator->next_squad_index = iterator->cur_group->first_leaf_child_index;
}

squad_datum *squad_group_squad_iterator_next(squad_group_squad_iterator *iterator)
{
	if (iterator->cur_group == NULL)
	{
		return NULL;
	}

	if (iterator->next_squad_index == NONE)
	{
		if (iterator->cur_group == iterator->root_group)
		{
			iterator->cur_group = NULL;
			return NULL;
		}

		long next_group_index = iterator->cur_group->next_sibling_index;
		if (next_group_index == NONE)
		{
			next_group_index = iterator->cur_group->parent_index;
			iterator->cur_group = SQUAD_GROUP_GET(next_group_index);
			iterator->next_squad_index = iterator->cur_group->first_leaf_child_index;
			return squad_group_squad_iterator_next(iterator);
		}
		else
		{
			while (next_group_index != NONE)
			{
				iterator->cur_group = SQUAD_GROUP_GET(next_group_index);
				next_group_index = iterator->cur_group->first_group_child_index;
			}
			iterator->next_squad_index = iterator->cur_group->first_leaf_child_index;
			return squad_group_squad_iterator_next(iterator);
		}
	}
	else
	{
		squad_datum *squad = SQUAD_GET(iterator->next_squad_index);
		iterator->last_squad_index = iterator->squad_index;
		iterator->squad_index = iterator->next_squad_index;
		iterator->next_squad_index = squad->next_sibling_index;
		return squad;
	}
}

void squad_area_iterator_new(squad_area_iterator *iterator, short squad_index, bool search_areas)
{
	squad_datum *squad = SQUAD_GET(squad_index);
	orders_definition *orders = squad_get_orders(squad);

	if (orders != NULL && TEST_FLAG(orders->flags, _order_follow_squad) && orders->follow_squad_index != NONE)
	{
		squad_area_iterator_new(iterator, orders->follow_squad_index, search_areas);
	}
	else
	{
		iterator->orders = orders;
		iterator->area_index = NONE;
		iterator->next_area_index = 0;
		iterator->squad_index = squad_index;

		if (iterator->orders != NULL)
		{
			iterator->zone_index = NONE;
		}
		else
		{
			squad_definition *squad_definition = squad_definition_get(squad_index);
			iterator->zone_index = squad_definition->initial_zone_index;
			if (squad_definition->initial_zone_index == NONE)
			{
				iterator->next_area_index = NONE;
			}
		}

		iterator->search_areas = search_areas;
	}
}

short squad_area_iterator_next(squad_area_iterator *iterator)
{
	short result = NONE;

	if (iterator->next_area_index != NONE)
	{
		squad_datum *squad = SQUAD_GET(iterator->squad_index);
		if (squad->follow_target_unit_index != NONE)
		{
			if (squad->num_dynamic_areas >= 0)
			{
				iterator->zone_index = squad->current_areas[iterator->next_area_index].zone_index;
				result = squad->current_areas[iterator->next_area_index].area_index;

				iterator->next_area_index++;
				if (iterator->next_area_index >= squad->num_dynamic_areas)
				{
					iterator->next_area_index = NONE;
				}
			}
		}
		else if (iterator->orders != NULL)
		{
			if (iterator->orders->area_set.count > 0)
			{
				while (iterator->next_area_index != NONE)
				{
					orders_area_reference_definition *area_ref = TAG_BLOCK_GET_ELEMENT(&iterator->orders->area_set, iterator->next_area_index, orders_area_reference_definition);

					iterator->next_area_index++;
					if (iterator->next_area_index >= iterator->orders->area_set.count)
					{
						iterator->next_area_index = NONE;
					}

					if (!TEST_FLAG(area_ref->flags, _order_area_search_bit) || iterator->search_areas)
					{
						iterator->zone_index = area_ref->zone_index;
						result = area_ref->area_index;
						break;
					}
				}
			}
		}
		else
		{
			match_assert(THIS_FILE, 0xe39, iterator->zone_index == squad_definition_get(iterator->squad_index)->initial_zone_index);
			match_assert(THIS_FILE, 0xe3a, iterator->zone_index != NONE);

			result = iterator->next_area_index;
			iterator->next_area_index++;
			if (iterator->next_area_index >= zone_definition_get(iterator->zone_index)->areas.count)
			{
				iterator->next_area_index = NONE;
			}
		}
	}

	iterator->area_index = result;
	return result;
}

void squad_group_add_group_child(long parent_index, long child_index)
{
	squad_group_datum *parent = SQUAD_GROUP_GET(parent_index);

	if (parent->first_group_child_index == NONE)
	{
		parent->first_group_child_index = child_index;
	}
	else
	{
		long prev_index = parent->first_group_child_index;
		squad_group_datum *prev;

		while (prev_index != NONE)
		{
			prev = SQUAD_GROUP_GET(prev_index);
			match_assert(THIS_FILE, 0xe5e, prev);
			prev_index = prev->next_sibling_index;
		}

		prev->next_sibling_index = child_index;
	}
}

void squad_group_add_leaf_child(long parent_index, long child_index)
{
	squad_group_datum *parent = SQUAD_GROUP_GET(parent_index);

	if (parent->first_leaf_child_index == NONE)
	{
		parent->first_leaf_child_index = child_index;
	}
	else
	{
		long prev_index = parent->first_leaf_child_index;
		squad_datum *prev;

		while (prev_index != NONE)
		{
			prev = SQUAD_GET(prev_index);
			match_assert(THIS_FILE, 0xe75, prev);
			prev_index = prev->next_sibling_index;
		}

		prev->next_sibling_index = child_index;
	}
}

long squad_get_by_name(char const *squad_name)
{
	return squad_get_by_name(global_scenario_get(), squad_name);
}

long squad_get_by_name(scenario *scenario, char const *squad_name)
{
	long result = NONE;
	if (scenario != NULL)
	{
		for (long i = 0; i < scenario->ai_squads.count; i++)
		{
			squad_definition *squad_def = TAG_BLOCK_GET_ELEMENT(&scenario->ai_squads, i, squad_definition);
			if (_strnicmp(squad_def->name, squad_name, 32) == 0)
			{
				result = i;
				break;
			}
		}
	}
	return result;
}

long squad_group_get_by_name(char const *squad_group_name)
{
	return squad_group_get_by_name(global_scenario_get(), squad_group_name);
}

long squad_group_get_by_name(scenario *scenario, char const *squad_group_name)
{
	long result = NONE;
	if (scenario != NULL)
	{
		for (long i = 0; i < scenario->ai_squad_groups.count; i++)
		{
			squad_group_definition *squad_group_def = TAG_BLOCK_GET_ELEMENT(&scenario->ai_squad_groups, i, squad_group_definition);
			if (_strnicmp(squad_group_def->name, squad_group_name, 32) == 0)
			{
				result = i;
				break;
			}
		}
	}
	return result;
}

void squad_set_blind(long squad_index, bool blind)
{
	if (ai_globals->ai_initialized_for_map)
	{
		squad_datum *squad = SQUAD_GET(squad_index);
		squad->blind = blind;
	}
}

void squad_set_deaf(long squad_index, bool deaf)
{
	if (ai_globals->ai_initialized_for_map)
	{
		squad_datum *squad = SQUAD_GET(squad_index);
		squad->deaf = deaf;
	}
}

void squad_debug_print_orders(long squad_index, short new_order_index)
{
	squad_definition *def = squad_definition_get(squad_index);
	squad_datum *squad = SQUAD_GET(squad_index);
	debug_print_orders(def->name, squad->orders_index, new_order_index);
}

void squad_group_debug_print_orders(long squad_group_index, short new_order_index)
{
	squad_group_definition *squad_group_definition = squad_group_definition_get(squad_group_index);
	squad_group_datum *group = SQUAD_GROUP_GET(squad_group_index);
	debug_print_orders(squad_group_definition->name, group->orders_index, new_order_index);
}

void debug_print_orders(char *name, long old_order_index, long new_order_index)
{
	orders_definition *new_orders = NULL;
	orders_definition *old_orders = NULL;

	if (new_order_index != NONE)
	{
		new_orders = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_orders, new_order_index, orders_definition);
	}

	if (old_order_index != NONE)
	{
		old_orders = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_orders, old_order_index, orders_definition);
	}

	if (new_orders == NULL || TEST_FLAG(new_orders->flags, _order_debug) ||
		old_orders == NULL || TEST_FLAG(old_orders->flags, _order_debug) ||
		AI_DEBUG_ENABLED(orders_print_entries) ||
		AI_DEBUG_ENABLED(orders_print_entries_verbose))
	{
		if (AI_DEBUG_ENABLED(orders_print_entries_verbose))
		{
			console_printf("ORDERS TRANSITION");
			console_printf("    Squad/group %s", name);
			if (old_orders != NULL)
			{
				console_printf("    %s -->", old_orders->name);
			}
			else
			{
				console_printf("    NONE -->");
			}
			if (new_orders != NULL)
			{
				console_printf("    %s", new_orders->name);
			}
			else
			{
				console_printf("    NONE");
			}
		}
		else
		{
			console_printf("%s: %s --> %s", name, old_orders != NULL ? old_orders->name : "NONE", new_orders != NULL ? new_orders->name : "NONE");
		}
	}
}
