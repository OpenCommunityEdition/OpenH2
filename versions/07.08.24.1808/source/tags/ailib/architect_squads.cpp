/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_dynamic_firing_position.h"
#include "ai/actor_firing_position.h"
#include "ai/actor_moving.h"
#include "ai/actor_types.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/ai_debug.h"
#include "ai/ai_orders.h"
#include "ai/ai_reference_frame.h"
#include "ai/ai_script.h"
#include "ai/character_definitions.h"
#include "ai/cl_engine.h"
#include "ai/clump.h"
#include "ai/event_handling.h"
#include "ai/firing_positions.h"
#include "ai/props.h"
#include "ai/squads.h"
#include "ai/styles.h"
#include "ai/swarms.h"
#include "ai/zone.h"
#include "architect/h2alang/h2alang.h"
#include "cache/cache_files.h"
#include "creatures/creature_definitions.h"
#include "cseries/cseries_errors.h"
#include "editor/editor_stubs.h"
#include "game/campaign.h"
#include "game/cheats.h"
#include "game/game.h"
#include "game/game_allegiance.h"
#include "game/game_time.h"
#include "game/players.h"
#include "hs/hs.h"
#include "hs/hs_scenario_definitions.h"
#include "main/console.h"
#include "math/integer_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "models/render_models.h"
#include "objects/object_scenario_definitions.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "physics/bsp3d.h"
#include "physics/collision_bsp_definitions.h"
#include "saved_games/game_state_allocation.h"
#include "scenario/scenario.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/string_ids.h"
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

#define THIS_FILE "..\\architect\\tags\\ailib\\architect_squads.cpp"

#define k_maximum_squads 335
#define k_maximum_squad_groups 100

static real const k_maximum_squad_adoption_distance = 15.0f;

/* ---------- macros */

#define SQUAD_GET(squad_index) (DATUM_GET_ABSOLUTE(squad_data, DATUM_INDEX_TO_ABSOLUTE_INDEX(squad_index), squad_datum))
#define SQUAD_GROUP_GET(squad_group_index) (DATUM_GET_ABSOLUTE(squad_group_data, DATUM_INDEX_TO_ABSOLUTE_INDEX(squad_group_index), squad_group_datum))
#define squad_definition_get(squad_index) (TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_squads, DATUM_INDEX_TO_ABSOLUTE_INDEX(squad_index), struct squad_definition))
#define squad_group_definition_get(squad_group_index) (TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_squad_groups, DATUM_INDEX_TO_ABSOLUTE_INDEX(squad_group_index), struct squad_group_definition))

/* ---------- types */

#ifdef TAG_BUILD

struct actor_starting_location_definition_v1
{
	real_point3d position;
	real facing;
	short pad10[4];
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
	c_old_string_id name;
	real_point3d position;
	real facing;
	short pad14[2];
	unsigned long unused18;
	short character_palette_index;
	short weapon_palette_index;
	short vehicle_type_index;
	short seat_preference;
	unsigned long unused24[2];
	short grenade_type;
	short pad2E;
	unsigned long unused30;
};

struct actor_starting_location_definition_v3
{
	c_old_string_id name;
	real_point3d position;
	real facing;
	short pad14[2];
	unsigned long flags;
	short character_palette_index;
	short weapon_palette_index;
	short vehicle_type_index;
	short seat_preference;
	unsigned long unused24[2];
	short grenade_type;
	short pad2E;
};

struct actor_starting_location_definition_v4
{
	c_old_string_id name;
	real_point3d position;
	short reference_frame;
	short pad12;
	real facing;
	unsigned long flags;
	short character_palette_index;
	short weapon_palette_index;
	short vehicle_type_index;
	short seat_preference;
	unsigned long unused24[2];
	short grenade_type;
	short swarm_count;
	string_id variant_name;
	string_id vehicle_variant_name;
};

struct actor_starting_location_definition_v5
{
	c_old_string_id name;
	real_point3d position;
	short reference_frame;
	short pad12;
	real_euler_angles2d facing_angles;
	unsigned long flags;
	short character_palette_index;
	short weapon_palette_index;
	short vehicle_type_index;
	short seat_preference;
	unsigned long unused28[2];
	short grenade_type;
	short swarm_count;
	string_id variant_name;
	string_id vehicle_variant_name;
	real initial_movement_distance;
	short emitter_index;
	short pad42;
};

struct move_position_definition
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
	tag_block move_positions;                     /* move_position_definition */
	tag_block starting_locations;                 /* actor_starting_location_definition */
	tag_block unusedDC;
};

struct squad_definition_v2
{
	char name[32];
	unsigned long flags;
	short team_index;
	short parent_index;
	unsigned long unused28[3];
	real squad_delay_time;
	unsigned long unused38[3];
	short normal_diff_count;
	short insane_diff_count;
	short major_upgrade;
	short pad4A;
	unsigned long unused4C[3];
	short vehicle_type_index;
	short character_palette_index;
	short initial_zone_index;
	short weapon_palette_index;
	short grenade_type;
	short initial_orders_index;
	string_id vehicle_variant_name;
	unsigned long unused68[2];
	tag_block starting_locations;                 /* actor_starting_location_definition */
	unsigned long unused7C[3];
};

#endif

struct squad_group_iterator
{
	c_data_iterator<squad_group_datum> iterator;
	long index;
};

/* ---------- prototypes */

void squads_build_hierarchy(void);
void squad_new(squad_definition *squad_definition);
void squad_group_new(squad_group_definition *squad_group_definition);
void squad_add_vehicle(long squad_index, long vehicle_index);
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
bool squad_group_valid_orders(squad_group_datum *squad_group);
orders_definition *squad_group_get_orders(squad_group_datum *squad_group);
static bool squad_activate(long squad_index);
static void squad_deactivate(long squad_index);
static void squad_group_activate(long squad_group_index);
void calculate_dynamic_areas(long squad_index, long order_index);
void squad_group_iterator_new(squad_group_iterator *iterator);
squad_group_datum *squad_group_iterator_next(squad_group_iterator *iterator);
void squad_group_add_group_child(long parent_index, long child_index);
void squad_group_add_leaf_child(long parent_index, long child_index);
#ifdef DEBUG
void debug_print_orders(char *name, long old_order_index, long new_order_index);
#else
#define debug_print_orders(name, old_order_index, new_order_index) ((void)0)
#endif

/* ---------- globals */

s_data_array *squad_data;
s_data_array *squad_group_data;
c_static_flags<k_behavior_names_count> style_all;

/* ---------- tag definitions */

#ifdef TAG_BUILD

extern enum_definition global_ai_grenade_type_enum;
extern tag_block_definition ai_animation_reference_block;
extern tag_block_definition character_palette_block;
extern tag_block_definition g_null_block;
extern tag_block_definition orders_block;
extern tag_block_definition scenario_vehicle_block;
extern tag_block_definition scenario_vehicle_palette_block;
extern tag_block_definition scenario_weapon_palette_block;
extern tag_block_definition squads_block;
extern tag_block_definition zone_block;

TAG_FLAGS(actor_starting_location_flags, k_actor_starting_location_flags_count)
{
	"initially asleep",
	"infection form explode",
	"n/a",
	"always place",
	"initially hidden"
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

TAG_ENUM(actor_initial_movement_mode_enum, k_actor_starting_movement_modes)
{
	"default",
	"climbing",
	"flying"
};

static TAG_REFERENCE_DEFINITION(starting_weapon_reference, WEAPON_DEFINITION_TAG);

static tag_field actor_starting_location_fields_v1[] =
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

static bool translate_starting_locations_v1_v2(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	if (version != 0 || old_element_size != sizeof(actor_starting_location_definition_v1))
	{
		match_assert(THIS_FILE, 170, 0);

		return false;
	}

	actor_starting_location_definition_v1 *old_location = (actor_starting_location_definition_v1 *)old_elements;
	actor_starting_location_definition *new_location = (actor_starting_location_definition *)new_elements;

	if (!valid_real(old_location->position.x))
	{
		return false;
	}

	if (!valid_real(old_location->position.y))
	{
		return false;
	}

	if (!valid_real(old_location->position.z))
	{
		return false;
	}

	if (!valid_real(old_location->facing))
	{
		return false;
	}

	csmemset(&new_location->name, 0, sizeof(new_location->name));
	new_location->position.point = old_location->position;
	new_location->position.reference_frame = NONE;
	new_location->facing_angles.yaw = old_location->facing;
	new_location->facing_angles.pitch = 0.0f;
	new_location->flags = 0;
	new_location->character_palette_index = old_location->character_palette_index;
	new_location->weapon_palette_index = old_location->weapon_palette_index;
	new_location->secondary_weapon_palette_index = NONE;
	new_location->vehicle_type_index = NONE;
	new_location->seat_preference = _ai_placement_seat_preference_default_bit;
	new_location->grenade_type = old_location->grenade_type;
	new_location->swarm_count = 0;
	new_location->emitter_index = NONE;
	destroy_tag_reference(&old_location->weapon);

	return true;
}

static tag_field actor_starting_location_fields_v2[] =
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

static bool translate_starting_locations_v2_v3(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	if (version != 1 || old_element_size != sizeof(actor_starting_location_definition_v2))
	{
		match_assert(THIS_FILE, 259, 0);

		return false;
	}

	actor_starting_location_definition_v2 *old_location = (actor_starting_location_definition_v2 *)old_elements;
	actor_starting_location_definition *new_location = (actor_starting_location_definition *)new_elements;

	new_location->name = old_location->name;
	new_location->position.point = old_location->position;
	new_location->position.reference_frame = NONE;
	new_location->facing_angles.yaw = old_location->facing;
	new_location->facing_angles.pitch = 0.0f;
	new_location->flags = 0;
	new_location->character_palette_index = old_location->character_palette_index;
	new_location->weapon_palette_index = old_location->weapon_palette_index;
	new_location->secondary_weapon_palette_index = NONE;
	new_location->vehicle_type_index = old_location->vehicle_type_index;
	new_location->seat_preference = old_location->seat_preference;
	new_location->grenade_type = old_location->grenade_type;
	new_location->swarm_count = 0;
	new_location->emitter_index = NONE;

	return true;
}

static tag_field actor_starting_location_fields_v3[] =
{
	{ _field_old_string_id, "name^" },
	{ _field_real_point3d, "position" },
	{ _field_angle, "facing:degrees" },
	FIELD_SKIP(2),
	FIELD_PAD(2),
	{ _field_long_flags, "flags", &actor_starting_location_flags },
	{ _field_short_block_index, "character type", &character_palette_block },
	{ _field_short_block_index, "initial weapon", &scenario_weapon_palette_block },
	{ _field_short_block_index, "vehicle type", &scenario_vehicle_palette_block },
	{ _field_enum, "seat type", &actor_seat_type_enum },
	FIELD_PAD(8),
	{ _field_enum, "grenade type", &global_ai_grenade_type_enum },
	FIELD_PAD(2),
	FIELD_TERMINATOR
};

static bool translate_starting_locations_v3_v4(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	if (version != 2 || old_element_size != sizeof(actor_starting_location_definition_v3))
	{
		match_assert(THIS_FILE, 349, 0);

		return false;
	}

	actor_starting_location_definition_v3 *old_location = (actor_starting_location_definition_v3 *)old_elements;
	actor_starting_location_definition *new_location = (actor_starting_location_definition *)new_elements;

	new_location->name = old_location->name;
	new_location->position.point = old_location->position;
	new_location->position.reference_frame = NONE;
	new_location->facing_angles.yaw = old_location->facing;
	new_location->facing_angles.pitch = 0.0f;
	new_location->flags = old_location->flags;
	new_location->character_palette_index = old_location->character_palette_index;
	new_location->weapon_palette_index = old_location->weapon_palette_index;
	new_location->secondary_weapon_palette_index = NONE;
	new_location->vehicle_type_index = old_location->vehicle_type_index;
	new_location->seat_preference = old_location->seat_preference;
	new_location->grenade_type = old_location->grenade_type;
	new_location->swarm_count = 0;
	new_location->emitter_index = NONE;

	return true;
}

static tag_field actor_starting_location_fields_v4[] =
{
	{ _field_old_string_id, "name^" },
	{ _field_real_point3d, "position" },
	{ _field_short_integer, "reference frame*" },
	FIELD_PAD(2),
	{ _field_angle, "facing:degrees" },
	{ _field_long_flags, "flags", &actor_starting_location_flags },
	{ _field_short_block_index, "character type", &character_palette_block },
	{ _field_short_block_index, "initial weapon", &scenario_weapon_palette_block },
	{ _field_short_block_index, "vehicle type", &scenario_vehicle_palette_block },
	{ _field_enum, "seat type", &actor_seat_type_enum },
	FIELD_PAD(8),
	{ _field_enum, "grenade type", &global_ai_grenade_type_enum },
	{ _field_short_integer, "swarm count#number of cretures in swarm if a swarm is spawned at this location" },
	{ _field_string_id, "actor variant name" },
	{ _field_string_id, "vehicle variant name" },
	FIELD_TERMINATOR
};

static bool translate_starting_locations_v4_v5(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	if (version != 3 || old_element_size != sizeof(actor_starting_location_definition_v4))
	{
		match_assert(THIS_FILE, 434, 0);

		return false;
	}

	actor_starting_location_definition_v4 *old_location = (actor_starting_location_definition_v4 *)old_elements;
	actor_starting_location_definition *new_location = (actor_starting_location_definition *)new_elements;

	new_location->name = old_location->name;
	new_location->position.point = old_location->position;
	new_location->position.reference_frame = old_location->reference_frame;
	new_location->facing_angles.yaw = old_location->facing;
	new_location->facing_angles.pitch = 0.0f;
	new_location->flags = old_location->flags;
	new_location->character_palette_index = old_location->character_palette_index;
	new_location->weapon_palette_index = old_location->weapon_palette_index;
	new_location->secondary_weapon_palette_index = NONE;
	new_location->vehicle_type_index = old_location->vehicle_type_index;
	new_location->seat_preference = old_location->seat_preference;
	new_location->grenade_type = old_location->grenade_type;
	new_location->swarm_count = old_location->swarm_count;
	new_location->variant_name = old_location->variant_name;
	new_location->vehicle_variant_name = old_location->vehicle_variant_name;
	new_location->emitter_index = NONE;

	return true;
}

static tag_field actor_starting_location_fields_v5[] =
{
	{ _field_old_string_id, "name^" },
	{ _field_real_point3d, "position" },
	{ _field_short_integer, "reference frame*" },
	FIELD_PAD(2),
	{ _field_real_euler_angles2d, "facing (yaw, pitch):degrees" },
	{ _field_long_flags, "flags", &actor_starting_location_flags },
	{ _field_short_block_index, "character type", &character_palette_block },
	{ _field_short_block_index, "initial weapon", &scenario_weapon_palette_block },
	{ _field_short_block_index, "vehicle type", &scenario_vehicle_palette_block },
	{ _field_enum, "seat type", &actor_seat_type_enum },
	FIELD_PAD(8),
	{ _field_enum, "grenade type", &global_ai_grenade_type_enum },
	{ _field_short_integer, "swarm count#number of cretures in swarm if a swarm is spawned at this location" },
	{ _field_string_id, "actor variant name" },
	{ _field_string_id, "vehicle variant name" },
	{ _field_real, "initial movement distance#before doing anything else, the actor will travel the given distance in its forward direction" },
	{ _field_short_block_index, "emitter vehicle", &scenario_vehicle_block },
	FIELD_PAD(2),
	FIELD_TERMINATOR
};

static bool translate_starting_locations_v5_v6(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	if (version != 4 || old_element_size != sizeof(actor_starting_location_definition_v5))
	{
		match_assert(THIS_FILE, 526, 0);

		return false;
	}

	actor_starting_location_definition_v5 *old_location = (actor_starting_location_definition_v5 *)old_elements;
	actor_starting_location_definition *new_location = (actor_starting_location_definition *)new_elements;

	new_location->name = old_location->name;
	new_location->position.point = old_location->position;
	new_location->position.reference_frame = old_location->reference_frame;
	new_location->facing_angles.yaw = old_location->facing_angles.yaw;
	new_location->facing_angles.pitch = old_location->facing_angles.pitch;
	new_location->flags = old_location->flags;
	new_location->character_palette_index = old_location->character_palette_index;
	new_location->weapon_palette_index = old_location->weapon_palette_index;
	new_location->secondary_weapon_palette_index = NONE;
	new_location->vehicle_type_index = old_location->vehicle_type_index;
	new_location->seat_preference = old_location->seat_preference;
	new_location->grenade_type = old_location->grenade_type;
	new_location->swarm_count = old_location->swarm_count;
	new_location->variant_name = old_location->variant_name;
	new_location->vehicle_variant_name = old_location->vehicle_variant_name;
	new_location->initial_movement_distance = old_location->initial_movement_distance;
	new_location->emitter_index = NONE;

	return true;
}

static bool translate_starting_locations_v6_v7(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	if (version != 5 || old_element_size != sizeof(actor_starting_location_definition_v5))
	{
		match_assert(THIS_FILE, 574, 0);

		return false;
	}

	actor_starting_location_definition_v5 *old_location = (actor_starting_location_definition_v5 *)old_elements;
	actor_starting_location_definition *new_location = (actor_starting_location_definition *)new_elements;

	new_location->name = old_location->name;
	new_location->position.point = old_location->position;
	new_location->position.reference_frame = old_location->reference_frame;
	new_location->facing_angles.yaw = old_location->facing_angles.yaw;
	new_location->facing_angles.pitch = old_location->facing_angles.pitch;
	new_location->flags = old_location->flags;
	new_location->character_palette_index = old_location->character_palette_index;
	new_location->weapon_palette_index = old_location->weapon_palette_index;
	new_location->secondary_weapon_palette_index = NONE;
	new_location->vehicle_type_index = old_location->vehicle_type_index;
	new_location->seat_preference = old_location->seat_preference;
	new_location->grenade_type = old_location->grenade_type;
	new_location->swarm_count = old_location->swarm_count;
	new_location->variant_name = old_location->variant_name;
	new_location->vehicle_variant_name = old_location->vehicle_variant_name;
	new_location->initial_movement_distance = old_location->initial_movement_distance;
	new_location->emitter_index = old_location->emitter_index;

	return true;
}

static tag_field actor_starting_location_fields_v6[] =
{
	{ _field_old_string_id, "name^" },
	{ _field_real_point3d, "position" },
	{ _field_short_integer, "reference frame*" },
	FIELD_PAD(2),
	{ _field_real_euler_angles2d, "facing (yaw, pitch):degrees" },
	{ _field_long_flags, "flags", &actor_starting_location_flags },
	{ _field_short_block_index, "character type", &character_palette_block },
	{ _field_short_block_index, "initial weapon", &scenario_weapon_palette_block },
	{ _field_short_block_index, "initial secondary weapon", &scenario_weapon_palette_block },
	FIELD_PAD(2),
	{ _field_short_block_index, "vehicle type", &scenario_vehicle_palette_block },
	{ _field_enum, "seat type", &actor_seat_type_enum },
	{ _field_enum, "grenade type", &global_ai_grenade_type_enum },
	{ _field_short_integer, "swarm count#number of cretures in swarm if a swarm is spawned at this location" },
	{ _field_string_id, "actor variant name" },
	{ _field_string_id, "vehicle variant name" },
	{ _field_real, "initial movement distance#before doing anything else, the actor will travel the given distance in its forward direction" },
	{ _field_short_block_index, "emitter vehicle", &scenario_vehicle_block },
	{ _field_enum, "initial movement mode", &actor_initial_movement_mode_enum },
	{ _field_string, "Placement script", NULL, 'hsbl' },
	FIELD_SKIP(2),
	FIELD_PAD(2),
	FIELD_TERMINATOR
};

static tag_field_set actor_starting_locations_field_sets[] =
{
	TAG_FIELD_SET(actor_starting_location_fields_v1, 0, translate_starting_locations_v1_v2, sizeof(actor_starting_location_definition_v1)),
	TAG_FIELD_SET(actor_starting_location_fields_v2, 0, translate_starting_locations_v2_v3, sizeof(actor_starting_location_definition_v2)),
	TAG_FIELD_SET(actor_starting_location_fields_v3, 0, translate_starting_locations_v3_v4, sizeof(actor_starting_location_definition_v3)),
	TAG_FIELD_SET(actor_starting_location_fields_v4, 0, translate_starting_locations_v4_v5, sizeof(actor_starting_location_definition_v4)),
	TAG_FIELD_SET(actor_starting_location_fields_v5, 0, translate_starting_locations_v5_v6, sizeof(actor_starting_location_definition_v5)),
	TAG_FIELD_SET(actor_starting_location_fields_v5, 0, translate_starting_locations_v6_v7, sizeof(actor_starting_location_definition_v5)),
	TAG_FIELD_SET(actor_starting_location_fields_v6, 0, NULL, sizeof(struct actor_starting_location_definition))
};

TAG_BLOCK_WITH_FIELD_SETS(actor_starting_locations_block, "actor_starting_locations_block", 32, actor_starting_locations_field_sets, NULL, NULL, NULL, NULL);

TAG_BLOCK(move_positions_block, 32, sizeof(struct move_position_definition), NULL, NULL, NULL)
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

TAG_ENUM(squad_unique_leader_type_enum, 5)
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
	"initially placed",
	"units not enterable by player"
};

TAG_ENUM(squad_team_enum, k_campaign_team_count)
{
	"default",
	"player",
	"human",
	"covenant",
	"flood",
	"sentinel",
	"heretic",
	"prophet",
	"unused8",
	"unused9",
	"unused10",
	"unused11",
	"unused12",
	"unused13",
	"unused14",
	"unused15"
};

GLOBAL_TAG_BLOCK(squad_groups_block, 100, sizeof(struct squad_group_definition), NULL, NULL, NULL)
{
	{ _field_string, "name^" },
	FIELD_USELESS_PAD(48),
	{ _field_short_block_index, "parent", &squad_groups_block, 'sqdt' },
	{ _field_short_block_index, "initial orders", &orders_block },
	FIELD_USELESS_PAD(48),
	FIELD_TERMINATOR
};

static tag_field squads_v1[] =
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
	{ _field_block, "", &g_null_block },
	FIELD_TERMINATOR
};

static bool translate_squads_v1_v2(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	bool result = true;

	if (version != 0 || old_element_size != sizeof(squad_definition_v1))
	{
		match_assert(THIS_FILE, 841, 0);

		return false;
	}

	squad_definition_v1 *old_squad = (squad_definition_v1 *)old_elements;
	squad_definition *new_squad = (squad_definition *)new_elements;

	tag_block_delete_all_elements(&old_squad->move_positions);
	destroy_tag_reference(&old_squad->weapon);
	new_squad->vehicle_type_index = NONE;
	csstrnzcpy(new_squad->name, old_squad->name, sizeof(new_squad->name));
	new_squad->flags = old_squad->flags;
	new_squad->team_index = old_squad->team_index;
	new_squad->parent_index = old_squad->parent_index;
	if (valid_real(old_squad->squad_delay_time))
	{
		new_squad->squad_delay_timer = old_squad->squad_delay_time;
	}
	else
	{
		new_squad->squad_delay_timer = 0.0f;
	}
	new_squad->normal_diff_count = old_squad->normal_diff_count;
	new_squad->insane_diff_count = old_squad->insane_diff_count;
	new_squad->major_upgrade = old_squad->major_upgrade;
	new_squad->character_palette_index = old_squad->character_palette_index;
	new_squad->initial_zone_index = old_squad->initial_zone_index;
	new_squad->weapon_palette_index = old_squad->weapon_palette_index;
	new_squad->secondary_weapon_palette_index = NONE;
	new_squad->grenade_type = old_squad->grenade_type;
	new_squad->initial_orders_index = old_squad->initial_orders_index;
	new_squad->starting_locations = old_squad->starting_locations;

	return result;
}

static tag_field squads_v2[] =
{
	{ _field_custom, NULL, (void *)0xffffffff, 'filt' },
	{ _field_string, "name^" },
	{ _field_long_flags, "flags", &squad_flags },
	{ _field_enum, "team", &squad_team_enum },
	{ _field_short_block_index, "parent", &squad_groups_block, 'sqdt' },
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
	{ _field_string_id, "vehicle variant" },
	FIELD_PAD(8),
	{ _field_block, "starting locations", &actor_starting_locations_block },
	FIELD_PAD(12),
	FIELD_TERMINATOR
};

static bool translate_squads_v2_v3(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	if (version != 1 || old_element_size != sizeof(squad_definition_v2))
	{
		match_assert(THIS_FILE, 970, 0);

		return false;
	}

	squad_definition_v2 *old_squad = (squad_definition_v2 *)old_elements;
	squad_definition *new_squad = (squad_definition *)new_elements;

	csstrnzcpy(new_squad->name, old_squad->name, sizeof(new_squad->name));
	new_squad->flags = old_squad->flags;
	new_squad->team_index = old_squad->team_index;
	new_squad->parent_index = old_squad->parent_index;
	new_squad->squad_delay_timer = old_squad->squad_delay_time;
	new_squad->normal_diff_count = old_squad->normal_diff_count;
	new_squad->insane_diff_count = old_squad->insane_diff_count;
	new_squad->major_upgrade = old_squad->major_upgrade;
	new_squad->vehicle_type_index = old_squad->vehicle_type_index;
	new_squad->character_palette_index = old_squad->character_palette_index;
	new_squad->initial_zone_index = old_squad->initial_zone_index;
	new_squad->weapon_palette_index = old_squad->weapon_palette_index;
	new_squad->secondary_weapon_palette_index = NONE;
	new_squad->grenade_type = old_squad->grenade_type;
	new_squad->initial_orders_index = old_squad->initial_orders_index;
	new_squad->vehicle_variant_name = old_squad->vehicle_variant_name;
	tag_block_move(&new_squad->starting_locations, &old_squad->starting_locations);

	return true;
}

static tag_field squads_v3[] =
{
	{ _field_custom, NULL, (void *)0xffffffff, 'filt' },
	{ _field_string, "name^" },
	{ _field_long_flags, "flags", &squad_flags },
	{ _field_enum, "team", &squad_team_enum },
	{ _field_short_block_index, "parent", &squad_groups_block, 'sqdt' },
	{ _field_real, "squad delay time:seconds" },
	{ _field_short_integer, "normal diff count#initial number of actors on normal difficulty" },
	{ _field_short_integer, "insane diff count#initial number of actors on insane difficulty (hard difficulty is midway between normal and insane)" },
	{ _field_enum, "major upgrade", &squad_major_upgrade_enum },
	FIELD_PAD(2),
	FIELD_USELESS_PAD(12),
	FIELD_EXPLANATION("Actor defaults", "The following default values are used for spawned actors"),
	{ _field_short_block_index, "vehicle type", &scenario_vehicle_palette_block },
	{ _field_short_block_index, "character type", &character_palette_block },
	{ _field_short_block_index, "initial zone", &zone_block },
	FIELD_PAD(2),
	{ _field_short_block_index, "initial weapon", &scenario_weapon_palette_block },
	{ _field_short_block_index, "initial secondary weapon", &scenario_weapon_palette_block },
	{ _field_enum, "grenade type", &global_ai_grenade_type_enum },
	{ _field_short_block_index, "initial order", &orders_block },
	{ _field_string_id, "vehicle variant" },
	FIELD_USELESS_PAD(8),
	{ _field_block, "starting locations", &actor_starting_locations_block },
	{ _field_string, "Placement script", NULL, 'hsbl' },
	FIELD_SKIP(2),
	FIELD_PAD(2),
	FIELD_TERMINATOR
};

static tag_field_set squads_field_sets[] =
{
	TAG_FIELD_SET(squads_v1, 0, translate_squads_v1_v2, sizeof(squad_definition_v1)),
	TAG_FIELD_SET(squads_v2, 0, translate_squads_v2_v3, sizeof(struct squad_definition_v2)),
	TAG_FIELD_SET(squads_v3, 0, NULL, sizeof(struct squad_definition))
};

TAG_BLOCK_WITH_FIELD_SETS(squads_block, "squads_block", 335, squads_field_sets, NULL, NULL, NULL, NULL);

#endif

/* ---------- code */

void squads_initialize(void)
{
	style_all.set_all();

	squad_data = data_new("squad", k_maximum_squads, sizeof(squad_datum), 0, THIS_FILE, 1186, (c_allocation_base *)g_gamestate_allocation);
	match_assert(THIS_FILE, 1187, squad_data);

	squad_group_data = data_new("squad group", k_maximum_squad_groups, sizeof(squad_group_datum), 0, THIS_FILE, 1189, (c_allocation_base *)g_gamestate_allocation);
	/* an original bug: squad_group_data was meant */
	match_assert(THIS_FILE, 1190, squad_data);
}

void squads_build_hierarchy(void)
{
	struct scenario *scenario = global_scenario_get();
	squad_datum *squad;
	squad_definition *squad_def;
	squad_group_datum *squad_group;
	squad_group_datum *squad_group_parent;
	squad_group_definition *squad_group_def;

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
		c_static_flags<k_maximum_squad_groups> parents_visited;
		parents_visited.clear();

		long parent_index = squad_group->parent_index;
		while (parent_index != NONE)
		{
			short absolute_index = (short)DATUM_INDEX_TO_ABSOLUTE_INDEX(parent_index);
			if (!parents_visited.test(absolute_index))
			{
				parents_visited.set(absolute_index, true);
				squad_group_parent = SQUAD_GROUP_GET(parent_index);
				parent_index = squad_group_parent->parent_index;
			}
			else
			{
				struct squad_group_definition *squad_group_definition = squad_group_definition_get(squad_group_index);
				/* "AI ERROR: Found loop in parentage chain for squad group %s" in 2004 */
#ifdef TAG_BUILD
				error(
					_error_category_ai,
					_error_silent,
					c_string_resource(2242).c_str(),
					c_string_converter(squad_group_definition->name).get_wide());
#else
				error(
					_error_category_ai,
					_error_silent,
					"AI ERROR: Found loop in parentage chain for squad group %s",
					squad_group_definition->name);
#endif
				/* "Reverting to parent NONE" in 2004 */
#ifdef TAG_BUILD
				error(_error_category_ai, _error_silent, c_string_resource(2243).c_str());
#else
				error(_error_category_ai, _error_silent, "Reverting to parent NONE");
#endif
				squad_group->parent_index = NONE;
				break;
			}
		}

		if (squad_group->parent_index != NONE)
		{
			squad_group_parent = SQUAD_GROUP_GET(squad_group->parent_index);
			(void)squad_group_parent;
			squad_group_add_group_child(squad_group->parent_index, squad_group_index);
		}
	}

	for (short squad_index = 0; squad_index < scenario->ai_squads.count; squad_index++)
	{
		squad = SQUAD_GET(squad_index);
		if (squad->parent_index != NONE)
		{
			squad_group_parent = SQUAD_GROUP_GET(squad->parent_index);
			(void)squad_group_parent;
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
		struct squad_definition *squad_definition = TAG_BLOCK_GET_ELEMENT(&scenario->ai_squads, squad_index, struct squad_definition);
		squad_new(squad_definition);
	}

	for (short squad_group_index = 0; squad_group_index < scenario->ai_squad_groups.count; squad_group_index++)
	{
		struct squad_group_definition *squad_group_definition = TAG_BLOCK_GET_ELEMENT(&scenario->ai_squad_groups, squad_group_index, struct squad_group_definition);
		squad_group_new(squad_group_definition);
	}

	squads_build_hierarchy();
}

void squad_new(squad_definition *squad_definition)
{
}

void squad_group_new(squad_group_definition *squad_group_definition)
{
	long squad_group_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_new(squad_group_data));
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
	squad_group->highest_combat_status = 0;
	squad_group->placed = false;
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
		struct squad_definition *squad_definition = squad_definition_get(iterator.index);
		bool place = TEST_FLAG(squad_definition->flags, _squad_initially_placed_bit);
		if (place)
		{
			squad_create(iterator.index, NONE, NONE, false, false);
		}
	}
}

void starting_location_new(actor_starting_location_definition *starting_location)
{
	/* an original bug: the size of the pointer; what is not set below keeps its old value */
	csmemset(starting_location, 0, sizeof(starting_location));
	starting_location->name.m_id = _string_id_empty_string;
	starting_location->position.point = *global_origin3d;
	starting_location->position.reference_frame = NONE;
	starting_location->facing_angles.yaw = 0.0f;
	starting_location->facing_angles.pitch = 0.0f;
	starting_location->flags = 0;
	starting_location->character_palette_index = NONE;
	starting_location->weapon_palette_index = NONE;
	starting_location->secondary_weapon_palette_index = NONE;
	starting_location->vehicle_type_index = NONE;
	starting_location->seat_preference = NONE;
	starting_location->grenade_type = NONE;
	starting_location->swarm_count = 0;
	starting_location->variant_name = _string_id_empty_string;
	starting_location->vehicle_variant_name = _string_id_empty_string;
	starting_location->initial_movement_distance = 0.0f;
	starting_location->initial_movement_mode = 0;
	starting_location->emitter_index = NONE;
	starting_location->placement_script_index = NONE;
	starting_location->placement_script_name[0] = '\0';
}

short squad_placement_find_seat(long vehicle_index, short seat_type, long *vehicle_index_ref, short *num_filled)
{
	short result = NONE;
	unit_seat_source seat_array[64];
	short num_seats = 0;

	num_seats = unit_get_all_seats(vehicle_index, seat_array, NUMBEROF(seat_array));
	for (short seat_array_index = 0; seat_array_index < num_seats; seat_array_index++)
	{
		unit_seat_source *seat = &seat_array[seat_array_index];
		if (unit_seat_filled(seat->unit_index, seat->seat_index))
		{
			if (num_filled != NULL)
			{
				*num_filled += 1;
			}
		}
		else if (result == NONE)
		{
			unit_seat const *seat_definition = seat->seat;
			bool compatible = false;

			if (seat_definition->ai_seat_type != _unit_ai_seat_none)
			{
				switch (seat_type)
				{
				case _ai_placement_seat_preference_default_bit:
					if (seat_definition->ai_seat_type != _unit_ai_seat_small_cargo &&
						seat_definition->ai_seat_type != _unit_ai_seat_large_cargo)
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
					match_assert(THIS_FILE, 1519, false);
					break;
				}
			}

			if (compatible)
			{
				result = seat->seat_index;
				if (vehicle_index_ref != NULL)
				{
					*vehicle_index_ref = seat->unit_index;
				}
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
	struct scenario *scenario = global_scenario_get();
	long best_vehicle_index = NONE;
	short best_num_seats_filled = 32767;
	short best_seat_index;

	match_assert(THIS_FILE, 1549, vehicle_seat_index);
	match_assert(THIS_FILE, 1550, seat_type != _ai_placement_seat_preference_no_vehicle_bit);

	if (seat_type == _ai_placement_seat_preference_driver_bit ||
		seat_type == _ai_placement_seat_preference_no_driver_bit)
	{
		goto done;
	}

	if (vehicle_list != NONE)
	{
		scenario_object_palette_entry *palette_entry = TAG_BLOCK_GET_ELEMENT(&scenario->vehicle_palette, vehicle_palette_index, scenario_object_palette_entry);

		while (current_vehicle_index != NONE)
		{
			vehicle_datum *vehicle = (vehicle_datum *)object_get_and_verify_type(current_vehicle_index, _object_mask_vehicle);
			if (palette_entry->reference.index == vehicle->definition_index)
			{
				short num_filled = 0;
				long temp_vehicle_index = NONE;
				short seat_index = squad_placement_find_seat(current_vehicle_index, seat_type, &temp_vehicle_index, &num_filled);

				if (seat_index != NONE && num_filled < best_num_seats_filled)
				{
					best_num_seats_filled = num_filled;
					best_vehicle_index = temp_vehicle_index;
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
			match_assert(THIS_FILE, 1592, best_seat_index != NONE);
			result = best_vehicle_index;
			*vehicle_seat_index = best_seat_index;
		}
	}

done:
	return result;
}

void ai_handle_squad_placement(long squad_index)
{
}

void squad_create(long squad_index, short scripted_starting_location_index, short count, bool callback, bool run_garbage_collection)
{
}

void squad_add_vehicle(long squad_index, long vehicle_index)
{
	squad_datum *squad = SQUAD_GET(squad_index);
	vehicle_datum *vehicle = (vehicle_datum *)object_get_and_verify_type(vehicle_index, _object_mask_vehicle);

	vehicle->vehicle.next_vehicle_index = squad->first_vehicle_index;
	squad->first_vehicle_index = vehicle_index;
}

void squad_remove_vehicle(long squad_index, long vehicle_index)
{
	bool found = false;
	squad_datum *squad = SQUAD_GET(squad_index);
	long *next_vehicle_index = &squad->first_vehicle_index;

	while (*next_vehicle_index != NONE)
	{
		vehicle_datum *current_vehicle = (vehicle_datum *)object_get_and_verify_type(*next_vehicle_index, _object_mask_vehicle);
		match_assert(THIS_FILE, 2151, DATUM_INDEX_TO_ABSOLUTE_INDEX(current_vehicle->vehicle.squad_index) == DATUM_INDEX_TO_ABSOLUTE_INDEX(squad_index));

		if (*next_vehicle_index == vehicle_index)
		{
			*next_vehicle_index = current_vehicle->vehicle.next_vehicle_index;
			found = true;
			break;
		}
		else
		{
			next_vehicle_index = &current_vehicle->vehicle.next_vehicle_index;
		}
	}

	if (!found)
	{
		/* "AI WARNING: Unable to find vehicle reference in squad_remove_vehicle" in 2004 */
#ifdef TAG_BUILD
		error(_error_silent, c_string_resource(2252).c_str());
#else
		error(_error_silent, "AI WARNING: Unable to find vehicle reference in squad_remove_vehicle");
#endif
	}
	else
	{
		vehicle_datum *vehicle = (vehicle_datum *)object_get_and_verify_type(vehicle_index, _object_mask_vehicle);
		vehicle->vehicle.squad_index = NONE;
	}
}

void squad_vehicle_change_squad(long vehicle_index, long squad_index)
{
	vehicle_datum *vehicle = (vehicle_datum *)object_get_and_verify_type(vehicle_index, _object_mask_vehicle);

	if (vehicle->vehicle.squad_index != NONE)
	{
		squad_remove_vehicle(vehicle->vehicle.squad_index, vehicle_index);
	}

	if (squad_index != NONE)
	{
		squad_datum *squad = SQUAD_GET(squad_index);
		squad_add_vehicle(squad_index, vehicle_index);

		if (DATUM_INDEX_TO_IDENTIFIER(squad_index) == 0)
		{
			vehicle->vehicle.squad_index = BUILD_DATUM_INDEX(squad->identifier, squad_index);
		}
		else
		{
			vehicle->vehicle.squad_index = squad_index;
		}
	}
}

bool squad_verify_script_references(long squad_index, bool suppress_errors)
{
	bool success = true;

#ifdef TAG_BUILD
	squad_definition *squad_def = squad_definition_get(squad_index);

	squad_def->placement_script_index = NONE;
	if (csstrnlen(squad_def->placement_script_name, sizeof(squad_def->placement_script_name)) > 0)
	{
		squad_def->placement_script_index = hs_find_script_by_name(squad_def->placement_script_name);
		if (squad_def->placement_script_index == NONE && !suppress_errors)
		{
			/* "AI ERROR: Placement script %s not found for squad %s" in 2004 */
			error(
				_error_category_design,
				_error_silent,
				c_string_resource(2253).c_str(),
				c_string_converter(squad_def->placement_script_name).get_wide(),
				c_string_converter(squad_def->name).get_wide());
			success = false;
		}
	}

	for (short i = 0; i < squad_def->starting_locations.count; i++)
	{
		actor_starting_location_definition *starting_location = TAG_BLOCK_GET_ELEMENT(&squad_def->starting_locations, i, actor_starting_location_definition);

		starting_location->placement_script_index = NONE;
		if (csstrnlen(starting_location->placement_script_name, sizeof(starting_location->placement_script_name)) > 0)
		{
			starting_location->placement_script_index = hs_find_script_by_name(starting_location->placement_script_name);
			if (starting_location->placement_script_index == NONE && !suppress_errors)
			{
				/* an original bug: the script of the squad is named, not that of the starting location */
				/* "AI ERROR: Placement script %s not found for squad %s, starting location %i" in 2004 */
				error(
					_error_category_design,
					_error_silent,
					c_string_resource(2254).c_str(),
					c_string_converter(squad_def->placement_script_name).get_wide(),
					c_string_converter(squad_def->name).get_wide(),
					i);
				success = false;
			}
		}
	}
#endif

	return success;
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
	long activation_test_time = game_seconds_to_ticks_round(1.0f);
	long status_update_time = game_seconds_to_ticks_round(2.0f);
	long update_time = game_seconds_to_ticks_round(0.5f);

	if (current_time % activation_test_time == 0)
	{
		squads_update_dirty_status();
		squads_test_activation();
		squad_groups_test_activation();
	}

	if (current_time % status_update_time == 10)
	{
		squad_groups_update_status();
		squads_update_orders();
	}

	squad_iterator iterator;
	squad_iterator_new(&iterator);
	squad_datum *squad;
	while ((squad = squad_iterator_next(&iterator)) != NULL)
	{
		if (((DATUM_INDEX_TO_ABSOLUTE_INDEX(iterator.index) + current_time) % update_time) == 0 &&
			TEST_FLAG(squad->flags, _squad_runtime_active_bit))
		{
			squad_update_status(iterator.index);
		}
	}

	squads_update_dirty_status();
}

void squads_update_dirty_status(void)
{
	squad_iterator iterator;
	squad_iterator_new(&iterator);
	squad_datum *squad;
	while ((squad = squad_iterator_next(&iterator)) != NULL)
	{
		if (TEST_FLAG(squad->flags, _squad_runtime_status_dirty_bit))
		{
			squad_update_status(iterator.index);
		}
	}
}

void squads_test_activation(void)
{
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
	bool active = false;

	long child_group_index = squad_group->first_group_child_index;
	while (child_group_index != NONE)
	{
		squad_group_test_activation(child_group_index);
		squad_group_datum *child_group = SQUAD_GROUP_GET(child_group_index);
		active |= child_group->active;
		child_group_index = child_group->next_sibling_index;
	}

	squad_datum *squad;
	long child_index = squad_group->first_leaf_child_index;
	while (child_index != NONE)
	{
		squad = SQUAD_GET(child_index);
		active |= TEST_FLAG(squad->flags, _squad_runtime_active_bit);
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
	squad_group_datum *group = SQUAD_GROUP_GET(squad_group_index);
	bool enemy_visible = false;
	short count = 0;
	short in_combat_count = 0;

	group->highest_combat_status = 0;
	group->original_count = 0;
	real total_strength = 0.0f;

	squad_group_datum *child_group;
	long child_group_index = group->first_group_child_index;
	while (child_group_index != NONE)
	{
		squad_group_update_status(child_group_index);
		child_group = SQUAD_GROUP_GET(child_group_index);

		count += child_group->current_count;
		in_combat_count += child_group->current_in_combat_count;
		enemy_visible |= child_group->enemy_visible;

		if (child_group->highest_combat_status > group->highest_combat_status)
		{
			group->highest_combat_status = child_group->highest_combat_status;
		}

		group->original_count += child_group->original_count;
		if (child_group->original_count > 0)
		{
			total_strength += (real)child_group->original_count * child_group->current_strength_fraction;
		}

		child_group_index = child_group->next_sibling_index;
	}

	squad_datum *child_squad;
	long child_index = group->first_leaf_child_index;
	while (child_index != NONE)
	{
		child_squad = SQUAD_GET(child_index);

		count += child_squad->current_count;
		in_combat_count += child_squad->current_in_combat_count;
		enemy_visible |= TEST_FLAG(child_squad->flags, _squad_runtime_sighted_enemy_bit);

		group->original_count += child_squad->original_count;
		if (child_squad->original_count > 0)
		{
			total_strength += (real)child_squad->original_count * child_squad->current_strength_fraction;
		}

		if (child_squad->highest_combat_status > group->highest_combat_status)
		{
			group->highest_combat_status = child_squad->highest_combat_status;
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
		if (squad_group->next_order_timer > 0)
		{
			squad_group->next_order_timer -= game_seconds_to_ticks_round(2.0f);
		}
	}

	squad_iterator s_iterator;
	squad_iterator_new(&s_iterator);
	squad_datum *squad;
	while ((squad = squad_iterator_next(&s_iterator)) != NULL)
	{
		if (squad->next_order_timer > 0)
		{
			squad->next_order_timer -= game_seconds_to_ticks_round(2.0f);
		}
	}

	squad_group_iterator_new(&sg_iterator);
	while ((squad_group = squad_group_iterator_next(&sg_iterator)) != NULL)
	{
		if (squad_group->parent_index == NONE)
		{
			squad_group_update_orders(sg_iterator.index, NONE);
		}
	}

	squad_iterator_new(&s_iterator);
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
}

void squad_update_orders(long squad_index, long forced_order_index)
{
}

void squad_group_change_order(long squad_group_index, short order_index, bool locked)
{
	squad_group_datum *squad_group = SQUAD_GROUP_GET(squad_group_index);
	squad_group->orders_index = order_index;
	squad_group->orders_locked = locked;
	squad_group->orders_start_time = game_time_get();
	squad_group->next_order_index = NONE;
	squad_group->next_order_timer = NONE;

	if (order_index != NONE)
	{
		run_entry_script(DATUM_INDEX_TO_ABSOLUTE_INDEX(squad_group_index) | (_ai_index_squad_group << 30), order_index);
	}
}

void squad_change_orders(long squad_index, short order_index, bool locked)
{
	squad_datum *squad = SQUAD_GET(squad_index);
	squad->orders_start_time = game_time_get();
	squad->next_order_index = NONE;
	squad->next_order_timer = NONE;
	squad->orders_in_secondary = false;

	if (squad->orders_index != order_index || TEST_FLAG(squad->flags, _squad_runtime_orders_locked_bit) != locked)
	{
		orders_definition *orders = NULL;
		if (order_index >= 0 && order_index < global_scenario_get()->ai_orders.count)
		{
			orders = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_orders, order_index, orders_definition);
		}

		squad->orders_index = order_index;
		SET_FLAG(squad->flags, _squad_runtime_orders_locked_bit, locked);
		squad->follow_target_unit_index = NONE;

		squad_actor_iterator iterator;
		squad_actor_iterator_new(&iterator, squad_index);
		actor_datum *actor;
		while ((actor = squad_actor_iterator_next(&iterator)) != NULL)
		{
		}

		if (orders != NULL)
		{
			if (TEST_FLAG(orders->flags, _order_follow_player))
			{
				calculate_dynamic_areas(squad_index, order_index);
			}

			run_entry_script(DATUM_INDEX_TO_ABSOLUTE_INDEX(squad_index), order_index);

			if (orders->style == NONE)
			{
				squad->style_bitvector.set_all();
			}
			else if (orders->style >= 0 && orders->style < global_scenario_get()->ai_style_palette.count)
			{
				tag_reference *style_palette_entry = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3101, global_scenario_get())->ai_style_palette, orders->style, tag_reference);
				if (style_palette_entry->index != NONE)
				{
					style_definition *style = (style_definition *)tag_get(STYLE_DEFINITION_TAG, style_palette_entry->index);
					squad->style_bitvector = style->behavior_flags;
				}
				else
				{
					/* "Invalid style reference in orders %s" in 2004 */
#ifdef TAG_BUILD
					error(_error_silent, c_string_resource(2255).c_str(), c_string_converter(orders->name).get_wide());
#else
					error(_error_silent, "Invalid style reference in orders %s", orders->name);
#endif
				}
			}
			else
			{
				/* "Invalid style index in orders definition %s" in 2004 */
#ifdef TAG_BUILD
				error(_error_silent, c_string_resource(2256).c_str(), c_string_converter(orders->name).get_wide());
#else
				error(_error_silent, "Invalid style index in orders definition %s", orders->name);
#endif
			}

			if (orders->force_combat_status > 0)
			{
				long last_clump_index = NONE;
				squad_actor_iterator_new(&iterator, squad_index);
				while ((actor = squad_actor_iterator_next(&iterator)) != NULL)
				{
					if (actor->meta.clump_index != NONE && actor->meta.clump_index != last_clump_index)
					{
						last_clump_index = actor->meta.clump_index;
					}
				}
			}
		}
		else
		{
			squad->style_bitvector = style_all;
		}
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
		long child_index;
		while (cur_index != NONE)
		{
			squad_group_datum *child_group = SQUAD_GROUP_GET(cur_index);
			if (child_group->placed)
			{
				hierarchical_set_orders_helper(cur_index, order_index, false);
			}
			cur_index = child_group->next_sibling_index;
		}

		child_index = squad_group->first_leaf_child_index;
		while (child_index != NONE)
		{
			squad_datum *child_squad = SQUAD_GET(child_index);
			if (TEST_FLAG(child_squad->flags, _squad_runtime_placed_bit))
			{
				orders_definition *orders = squad_get_orders(child_squad);
				if (orders == NULL || !TEST_FLAG(orders->flags, _order_locked))
				{
					squad_change_orders(child_index, order_index, false);
				}
			}
			child_index = child_squad->next_sibling_index;
		}
	}
}

void hierarchical_set_orders(long squad_group_index, short order_index)
{
	hierarchical_set_orders_helper(squad_group_index, order_index, true);
}

bool squad_arrived(long squad_index)
{
	bool result = true;
	squad_actor_iterator iterator;
	squad_actor_iterator_new(&iterator, squad_index);

	actor_datum *actor;
	while (result && (actor = squad_actor_iterator_next(&iterator)) != NULL)
	{
		result &= actor->state.arrived;
	}

	return result;
}

bool squad_in_vehicles(long squad_index)
{
	bool result = true;
	squad_actor_iterator iterator;
	squad_actor_iterator_new(&iterator, squad_index);

	actor_datum *actor;
	while (result && (actor = squad_actor_iterator_next(&iterator)) != NULL)
	{
		result &= (actor->input.root_vehicle_index != NONE);
	}

	return result;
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
	else
	{
		return NULL;
	}
}

orders_definition *squad_get_orders(squad_datum *squad)
{
	if (squad_valid_orders(squad))
	{
		return TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_orders, squad->orders_index, orders_definition);
	}
	else
	{
		return NULL;
	}
}

void squad_update_status(long squad_index)
{
}

void major_upgrade_chance(long character_definition_index, short upgrade_type, bool *force_major, bool *is_random, real *random_chance)
{
	character_placement_properties *placement_properties = character_definition_placement_properties_get(character_definition_index);
	if (placement_properties != NULL)
	{
		short difficulty = game_difficulty_level_get();

		match_assert(THIS_FILE, 3445, force_major && is_random && random_chance);
		match_assert(THIS_FILE, 3446, (difficulty >= 0) && (difficulty < k_campaign_difficulty_levels_count));

		switch (upgrade_type)
		{
		case _squad_major_upgrade_none:
			*is_random = false;
			*force_major = false;
			break;
		case _squad_major_upgrade_all:
			if (placement_properties->many_upgrade_chance[difficulty] > 0.0f)
			{
				*is_random = false;
				*force_major = true;
			}
			else
			{
				*is_random = true;
				*random_chance = 0.0f;
			}
			break;
		case _squad_major_upgrade_few:
			*is_random = true;
			*random_chance = placement_properties->few_upgrade_chance[difficulty];
			break;
		case _squad_major_upgrade_many:
			*is_random = true;
			*random_chance = placement_properties->many_upgrade_chance[difficulty];
			break;
		default:
			*is_random = true;
			*random_chance = placement_properties->normal_upgrade_chance[difficulty];
			break;
		}
	}
	else
	{
		*is_random = false;
		*force_major = false;
	}

	if (ice_cream_flavor_available(_ice_cream_flavor_thunderstorm))
	{
		*is_random = false;
		*force_major = true;
	}
}

bool squad_consider_major_upgrade(short squad_index, real upgrade_chance)
{
	return true;
}

bool squad_force_activate(long squad_index)
{
	squad_datum *squad = SQUAD_GET(squad_index);
	squad->remain_active_timer = (short)game_seconds_to_ticks_round(5.0f);
	return squad_activate(squad_index);
}

static bool squad_activate(long squad_index)
{
	return false;
}

void squad_force_deactivate(long squad_index)
{
	squad_datum *squad = SQUAD_GET(squad_index);
	squad->remain_active_timer = 0;
	squad_deactivate(squad_index);
}

static void squad_deactivate(long squad_index)
{
}

static void squad_group_activate(long squad_group_index)
{
	squad_group_datum *squad_group = SQUAD_GROUP_GET(squad_group_index);
	squad_group->active = true;
}

void squad_attach_actor(long actor_index, short squad_index, bool has_previous_team)
{
}

void squad_detach_actor(long actor_index, bool died)
{
}

void squadless_attach_actor(long actor_index)
{
}

void squadless_detach_actor(long actor_index)
{
}

void squad_load_in_squad(long child_squad_index, long parent_squad_index)
{
	if (child_squad_index == NONE || parent_squad_index == NONE)
	{
		return;
	}
	else
	{
		squad_datum *child_squad = SQUAD_GET(child_squad_index);
		squad_datum *parent_squad = SQUAD_GET(parent_squad_index);

		squad_actor_iterator iterator;
		actor_datum *actor;

		long child_vehicle_index = child_squad->first_vehicle_index;
		while (child_vehicle_index != NONE)
		{
			vehicle_datum *child_vehicle = (vehicle_datum *)object_get_and_verify_type(child_vehicle_index, _object_mask_vehicle);
			vehicle_definition *child_vehicle_definition = (vehicle_definition *)tag_get(VEHICLE_DEFINITION_TAG, child_vehicle->definition_index);

			long parent_vehicle_index = parent_squad->first_vehicle_index;
			while (parent_vehicle_index != NONE)
			{
				long vehicle_index = NONE;
				vehicle_datum *parent_vehicle = (vehicle_datum *)object_get_and_verify_type(parent_vehicle_index, _object_mask_vehicle);
				short seat_type = (child_vehicle_definition->vehicle.vehicle_size != 0) ? _ai_placement_seat_preference_large_cargo_bit : _ai_placement_seat_preference_small_cargo_bit;
				short seat_index = squad_placement_find_seat(parent_vehicle_index, seat_type, &vehicle_index, NULL);

				if (seat_index != NONE)
				{
					match_assert(THIS_FILE, 4089, vehicle_index != NONE);
					unit_action_request request;
					request.type = _unit_action_vehicle_enter;
					request.vehicle_enter.vehicle_index = vehicle_index;
					request.vehicle_enter.seat_index = seat_index;
					request.vehicle_enter.immediate = true;
					request.vehicle_enter.force_entry = false;
					if (unit_action_submit(child_vehicle_index, &request))
					{
						break;
					}
				}
				parent_vehicle_index = parent_vehicle->vehicle.next_vehicle_index;
			}
			child_vehicle_index = child_vehicle->vehicle.next_vehicle_index;
		}

		squad_actor_iterator_new(&iterator, child_squad_index);
		while ((actor = squad_actor_iterator_next(&iterator)) != NULL)
		{
			unit_datum *actor_unit = (unit_datum *)object_get_and_verify_type(actor->meta.unit_index, _object_mask_unit);
			if (actor_unit->object.parent_object_index != NONE)
			{
				long root_object_index = object_get_root_object(actor_unit->object.parent_object_index);
				unit_datum *root_object = (unit_datum *)object_get_and_verify_type(root_object_index, _object_mask_all);
				if (root_object->object.object_identifier.get_type() == _object_type_vehicle)
				{
					vehicle_datum *root_vehicle = (vehicle_datum *)root_object;
					if (DATUM_INDEX_TO_ABSOLUTE_INDEX(root_vehicle->vehicle.squad_index) == DATUM_INDEX_TO_ABSOLUTE_INDEX(child_squad_index))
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
					long vehicle_index = NONE;
					vehicle_datum *parent_vehicle = (vehicle_datum *)object_get_and_verify_type(parent_vehicle_index, _object_mask_vehicle);
					short seat_index = squad_placement_find_seat(parent_vehicle_index, _ai_placement_seat_preference_default_bit, &vehicle_index, NULL);

					if (seat_index != NONE)
					{
						match_assert(THIS_FILE, 4152, vehicle_index != NONE);
						unit_action_request request;
						request.type = _unit_action_vehicle_enter;
						request.vehicle_enter.vehicle_index = vehicle_index;
						request.vehicle_enter.seat_index = seat_index;
						request.vehicle_enter.immediate = true;
						request.vehicle_enter.force_entry = false;
						if (unit_action_submit(actor->meta.unit_index, &request))
						{
							break;
						}
					}
					parent_vehicle_index = parent_vehicle->vehicle.next_vehicle_index;
				}
			}
		}
	}
}

short squad_get_runtime_structure_bsp_reference_index(long squad_index)
{
	squad_datum *squad = SQUAD_GET(squad_index);
	return squad->runtime_structure_bsp_reference_index;
}

bool squad_runtime_within_structure_bsp(long squad_index)
{
	return true;
}

void squad_set_runtime_structure_bsp_reference_index(long squad_index, short bsp_index)
{
	squad_datum *squad = SQUAD_GET(squad_index);
	squad->runtime_structure_bsp_reference_index = bsp_index;
}

bool squad_starting_within_structure_bsp(long squad_index, structure_bsp *structure_bsp)
{
	return true;
}

void calculate_dynamic_areas(long squad_index, long order_index)
{
}

real squad_adoption_distance_to_actor(long squad_index, long actor_index, short type)
{
	return 0.0f;
}

long squad_actor_adopt_squad(long actor_index, short type)
{
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	real best_distance = k_maximum_squad_adoption_distance;
	squad_iterator iterator;
	squad_datum *squad;
	long result = NONE;

	squad_iterator_new(&iterator);
	while ((squad = squad_iterator_next(&iterator)) != NULL)
	{
		if (TEST_FLAG(squad->flags, _squad_runtime_active_bit))
		{
			real distance_scale;
			if (squad->team_index == actor->meta.team_index)
			{
				distance_scale = 1.0f;
			}
			else if (!game_team_is_enemy(squad->team_index, actor->meta.team_index))
			{
				distance_scale = 1.333f;
			}
			else
			{
				distance_scale = 0.0f;
			}

			if (distance_scale > 0.0f)
			{
				real distance = squad_adoption_distance_to_actor(iterator.index, actor_index, type);
				if (distance < k_real_max)
				{
					if (iterator.index == actor->meta.prevehicle_squad_index)
					{
						distance_scale *= 0.666f;
					}
					distance *= distance_scale;
					if (distance < best_distance)
					{
						result = iterator.index;
						best_distance = distance;
					}
				}
			}
		}
	}

	return result;
}

void actor_update_squad_status(long actor_index)
{
}

void squad_iterator_new(squad_iterator *iterator)
{
}

squad_datum *squad_iterator_next(squad_iterator *iterator)
{
	squad_datum *squad = NULL;

	return squad;
}

void squad_actor_iterator_new(squad_actor_iterator *iterator, long squad_index)
{
}

actor_datum *squad_actor_iterator_next(squad_actor_iterator *iterator)
{
	actor_datum *actor = NULL;

	return actor;
}

void squad_group_iterator_new(squad_group_iterator *iterator)
{
}

squad_group_datum *squad_group_iterator_next(squad_group_iterator *iterator)
{
	squad_group_datum *squad_group = NULL;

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
	else
	{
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
}

void squad_area_iterator_new(squad_area_iterator *iterator, short squad_index, short area_type_flags, short area_type)
{
	if (squad_index == NONE)
	{
		iterator->next_area_index = NONE;
		return;
	}

	squad_datum *squad = SQUAD_GET(squad_index);
	orders_definition *orders = squad_get_orders(squad);

	if (orders != NULL && TEST_FLAG(orders->flags, _order_follow_squad) && orders->follow_squad_index != NONE)
	{
		squad_area_iterator_new(iterator, orders->follow_squad_index, area_type_flags, area_type);
		return;
	}

	iterator->orders = orders;
	iterator->area_index = NONE;
	iterator->next_area_index = 0;
	iterator->squad_index = squad_index;

	if (orders != NULL)
	{
		iterator->zone_index = NONE;
		if (TEST_FLAG(area_type_flags, _zone_set_goal) && !TEST_FLAG(area_type_flags, _zone_set_default))
		{
			bool goal_area_done = false;
			tag_block *area_set = squad->orders_in_secondary ? &orders->secondary_area_set : &orders->primary_area_set;
			for (short ref_index = 0; ref_index < area_set->count; ref_index++)
			{
				orders_area_reference_definition *area_ref = !squad->orders_in_secondary ?
					TAG_BLOCK_GET_ELEMENT(&orders->primary_area_set, ref_index, orders_area_reference_definition) :
					TAG_BLOCK_GET_ELEMENT(&orders->secondary_area_set, ref_index, orders_area_reference_definition);
				if (area_ref->area_type == _zone_set_goal)
				{
					goal_area_done = true;
					break;
				}
			}
			if (!goal_area_done)
			{
				area_type_flags |= FLAG(_zone_set_default);
			}
		}
	}
	else
	{
		struct squad_definition *squad_definition = squad_definition_get(squad_index);
		iterator->zone_index = squad_definition->initial_zone_index;
		if (squad_definition->initial_zone_index == NONE)
		{
			iterator->next_area_index = NONE;
		}
		else
		{
			struct zone_definition *zone_definition = zone_definition_get(iterator->zone_index);
			if (zone_definition->areas.count > 0)
			{
				iterator->next_area_index = 0;
			}
			else
			{
				iterator->next_area_index = NONE;
			}
		}
	}

	iterator->area_type_flags = area_type_flags;
	iterator->unknownB = 0;
	iterator->vehicle_areas = false;
	iterator->all_areas = false;

	if (area_type == _squad_area_any)
	{
		iterator->all_areas = true;
	}
	else if (area_type == _squad_area_vehicle)
	{
		iterator->vehicle_areas = true;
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
				while (iterator->next_area_index != NONE)
				{
					short zone_index = squad->current_areas[iterator->next_area_index].zone_index;
					short area_index = squad->current_areas[iterator->next_area_index].area_index;
					struct zone_definition *zone_definition = zone_definition_get(zone_index);
					area_definition *area = TAG_BLOCK_GET_ELEMENT(&zone_definition->areas, area_index, area_definition);

					iterator->next_area_index++;
					if (iterator->next_area_index >= squad->num_dynamic_areas)
					{
						iterator->next_area_index = NONE;
					}

					if (iterator->all_areas || TEST_FLAG(area->flags, _area_flags_vehicle_bit) == iterator->vehicle_areas)
					{
						iterator->zone_index = zone_index;
						result = area_index;
						break;
					}
				}
			}
		}
		else if (iterator->orders != NULL)
		{
			tag_block *area_set = squad->orders_in_secondary ? &iterator->orders->secondary_area_set : &iterator->orders->primary_area_set;
			if (area_set->count > 0)
			{
				while (iterator->next_area_index != NONE)
				{
					orders_area_reference_definition *area_ref = !squad->orders_in_secondary ?
						TAG_BLOCK_GET_ELEMENT(&iterator->orders->primary_area_set, iterator->next_area_index, orders_area_reference_definition) :
						TAG_BLOCK_GET_ELEMENT(&iterator->orders->secondary_area_set, iterator->next_area_index, orders_area_reference_definition);

					iterator->next_area_index++;
					if (iterator->next_area_index >= area_set->count)
					{
						iterator->next_area_index = NONE;
					}

					if (TEST_FLAG(iterator->area_type_flags, area_ref->area_type))
					{
						short zone_index = area_ref->zone_index;
						if (zone_index >= 0 && zone_index < global_scenario_get()->ai_zones.count)
						{
							struct zone_definition *zone_definition = zone_definition_get(zone_index);
							short area_index = area_ref->area_index;
							if (area_index >= 0 && area_index < zone_definition->areas.count)
							{
								area_definition *area = TAG_BLOCK_GET_ELEMENT(&zone_definition->areas, area_index, area_definition);
								if (iterator->all_areas || TEST_FLAG(area->flags, _area_flags_vehicle_bit) == iterator->vehicle_areas)
								{
									iterator->zone_index = zone_index;
									result = area_index;
									break;
								}
							}
							else
							{
								/* "AI ERROR: Area reference in order %s is invalid" in 2004 */
#ifdef TAG_BUILD
								error(
									_error_category_ai,
									_error_silent,
									c_string_resource(2260).c_str(),
									c_string_converter(iterator->orders->name).get_wide());
#else
								error(
									_error_category_ai,
									_error_silent,
									"AI ERROR: Area reference in order %s is invalid",
									iterator->orders->name);
#endif
							}
						}
						else
						{
							/* "AI ERROR: Zone reference in order %s is invalid" in 2004 */
#ifdef TAG_BUILD
							error(
								_error_category_ai,
								_error_silent,
								c_string_resource(2261).c_str(),
								c_string_converter(iterator->orders->name).get_wide());
#else
							error(
								_error_category_ai,
								_error_silent,
								"AI ERROR: Zone reference in order %s is invalid",
								iterator->orders->name);
#endif
						}
					}
				}
			}
		}
		else
		{
			match_assert(THIS_FILE, 4979, iterator->zone_index == squad_definition_get(iterator->squad_index)->initial_zone_index);
			match_assert(THIS_FILE, 4980, iterator->zone_index != NONE);

			while (iterator->next_area_index != NONE)
			{
				short area_index = iterator->next_area_index;
				struct zone_definition *zone_definition = zone_definition_get(iterator->zone_index);

				if (area_index >= 0 && area_index < zone_definition->areas.count)
				{
					area_definition *area = TAG_BLOCK_GET_ELEMENT(&zone_definition->areas, area_index, area_definition);

					iterator->next_area_index++;
					if (iterator->next_area_index >= zone_definition_get(iterator->zone_index)->areas.count)
					{
						iterator->next_area_index = NONE;
					}

					if (iterator->all_areas || TEST_FLAG(area->flags, _area_flags_vehicle_bit) == iterator->vehicle_areas)
					{
						result = area_index;
						break;
					}
				}
				else
				{
					iterator->next_area_index = NONE;
					result = NONE;
					break;
				}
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
		squad_group_datum *prev = NULL;

		while (prev_index != NONE)
		{
			prev = SQUAD_GROUP_GET(prev_index);
			match_assert(THIS_FILE, 5037, prev);
			prev_index = prev->next_sibling_index;
		}

		if (prev != NULL)
		{
			prev->next_sibling_index = child_index;
		}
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
			match_assert(THIS_FILE, 5064, prev);
			prev_index = prev->next_sibling_index;
		}

		prev->next_sibling_index = (short)child_index;
	}
}

bool squad_ancestor_of_squad_group(long squad_index, long squad_group_index)
{
	bool result = false;
	squad_datum *squad = SQUAD_GET(squad_index);
	long current_group_index = squad->parent_index;

	while (current_group_index != NONE)
	{
		if (current_group_index == squad_group_index)
		{
			result = true;
			break;
		}
		squad_group_datum *group = SQUAD_GROUP_GET(current_group_index);
		current_group_index = group->parent_index;
	}

	return result;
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
}

void squad_set_deaf(long squad_index, bool deaf)
{
}

void squads_handle_deleted_unit(long deleted_object_index)
{
	squad_iterator iterator;
	squad_iterator_new(&iterator);
	squad_datum *squad;
	while ((squad = squad_iterator_next(&iterator)) != NULL)
	{
		if (squad->follow_target_unit_index == deleted_object_index)
		{
			squad->follow_target_unit_index = NONE;
		}
	}
}

#ifdef DEBUG
void squad_debug_print_orders(long squad_index, short new_order_index)
{
	squad_definition *def = squad_definition_get(squad_index);
	squad_datum *squad = SQUAD_GET(squad_index);
	debug_print_orders(def->name, squad->orders_index, new_order_index);
}

void squad_group_debug_print_orders(long squad_group_index, short new_order_index)
{
	struct squad_group_definition *squad_group_definition = squad_group_definition_get(squad_group_index);
	squad_group_datum *group = SQUAD_GROUP_GET(squad_group_index);
	debug_print_orders(squad_group_definition->name, group->orders_index, new_order_index);
}
#endif

#ifdef DEBUG
void debug_print_orders(char *name, long old_order_index, long new_order_index)
{
}
#endif
