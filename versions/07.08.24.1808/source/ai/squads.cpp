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

#define THIS_FILE "..\\ai\\squads.cpp"

#define k_maximum_squads 335
#define k_maximum_squad_groups 100
#define k_maximum_starting_locations 32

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
static void ai_handle_squad_group_placement(long squad_group_index, c_static_flags<k_maximum_squad_groups> *groups_visited);
static long emitter_index_get_runtime_object_index(short emitter_index);
static bool starting_location_emitter_is_usable(long squad_index, short starting_location_index);
static bool emitter_is_usable(long vehicle_index);
static void mark_unusable_starting_locations(long squad_index, c_static_flags<k_maximum_starting_locations> *disallowed_locations);
void squad_add_vehicle(long squad_index, long vehicle_index);
static void squad_run_placement_script(long actor_index, long squad_index, short starting_location_index);
void squads_test_activation(void);
static bool squad_test_activation_cluster_bit_vector(long squad_index, long bit_vector_size, unsigned long const *bit_vector);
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
static long squad_place_actor(short squad_index, short starting_location_index, long emitter_object_index, bool run_garbage_collection);
static short squad_get_actor_starting_location(long squad_index, c_static_flags<k_maximum_starting_locations> *available_flags, c_static_flags<k_maximum_starting_locations> *unusable_flags);
static short starting_location_get_priority(actor_starting_location_definition *starting_location);
static void squad_reset_starting_locations(short squad_index, c_static_flags<k_maximum_starting_locations> *available_flags);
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

#ifdef DEBUG
static bool force_active_in_editor = true;
#endif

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
	if (version == 0 && old_element_size == sizeof(actor_starting_location_definition_v1))
	{
		actor_starting_location_definition_v1 *old_location = (actor_starting_location_definition_v1 *)old_elements;
		actor_starting_location_definition *new_location = (actor_starting_location_definition *)new_elements;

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

	match_assert(THIS_FILE, 154, 0);

	return false;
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
	if (version == 1 && old_element_size == sizeof(actor_starting_location_definition_v2))
	{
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

	match_assert(THIS_FILE, 236, 0);

	return false;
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
	if (version == 2 && old_element_size == sizeof(actor_starting_location_definition_v3))
	{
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

	match_assert(THIS_FILE, 326, 0);

	return false;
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
	if (version == 3 && old_element_size == sizeof(actor_starting_location_definition_v4))
	{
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

	match_assert(THIS_FILE, 411, 0);

	return false;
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
	if (version == 4 && old_element_size == sizeof(actor_starting_location_definition_v5))
	{
		actor_starting_location_definition_v5 *old_location = (actor_starting_location_definition_v5 *)old_elements;
		actor_starting_location_definition *new_location = (actor_starting_location_definition *)new_elements;

		new_location->name = old_location->name;
		new_location->position.point = old_location->position;
		new_location->position.reference_frame = old_location->reference_frame;
		new_location->facing_angles = old_location->facing_angles;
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

	match_assert(THIS_FILE, 503, 0);

	return false;
}

static bool translate_starting_locations_v6_v7(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	if (version == 5 && old_element_size == sizeof(actor_starting_location_definition_v5))
	{
		actor_starting_location_definition_v5 *old_location = (actor_starting_location_definition_v5 *)old_elements;
		actor_starting_location_definition *new_location = (actor_starting_location_definition *)new_elements;

		new_location->name = old_location->name;
		new_location->position.point = old_location->position;
		new_location->position.reference_frame = old_location->reference_frame;
		new_location->facing_angles = old_location->facing_angles;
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

	match_assert(THIS_FILE, 551, 0);

	return false;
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
	if (version == 0 && old_element_size == sizeof(squad_definition_v1))
	{
		squad_definition_v1 *old_squad = (squad_definition_v1 *)old_elements;
		squad_definition *new_squad = (squad_definition *)new_elements;

		tag_block_delete_all_elements(&old_squad->move_positions);
		destroy_tag_reference(&old_squad->weapon);
		new_squad->vehicle_type_index = NONE;
		csstrnzcpy(new_squad->name, old_squad->name, sizeof(new_squad->name));
		new_squad->flags = old_squad->flags;
		new_squad->team_index = old_squad->team_index;
		new_squad->parent_index = old_squad->parent_index;
		new_squad->squad_delay_timer = old_squad->squad_delay_time;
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

		return true;
	}

	match_assert(THIS_FILE, 806, 0);

	return false;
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
	if (version == 1 && old_element_size == sizeof(squad_definition_v2))
	{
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

	match_assert(THIS_FILE, 935, 0);

	return false;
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

	squad_data = data_new("squad", k_maximum_squads, sizeof(squad_datum), 0, THIS_FILE, 0x47f, (c_allocation_base *)g_gamestate_allocation);
	match_assert(THIS_FILE, 1152, squad_data);

	squad_group_data = data_new("squad group", k_maximum_squad_groups, sizeof(squad_group_datum), 0, THIS_FILE, 0x482, (c_allocation_base *)g_gamestate_allocation);
	/* an original bug: squad_group_data was meant */
	match_assert(THIS_FILE, 1155, squad_data);
}

void squads_build_hierarchy(void)
{
	struct scenario *scenario = global_scenario_get();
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
				error(_error_category_ai, _error_silent, "AI ERROR: Found loop in parentage chain for squad group %s", squad_group_definition->name);
				error(_error_category_ai, _error_silent, "Reverting to parent NONE");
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
	long squad_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_new(squad_data));
	squad_datum *squad = SQUAD_GET(squad_index);

	squad->flags = 0;
	SET_FLAG(squad->flags, _squad_runtime_blind_bit, TEST_FLAG(squad_definition->flags, _squad_blind_bit));
	SET_FLAG(squad->flags, _squad_runtime_deaf_bit, TEST_FLAG(squad_definition->flags, _squad_deaf_bit));
	squad->first_actor_index = NONE;
	squad->first_vehicle_index = NONE;
	squad->last_active_time = NONE;
	squad->ticks_outside_of_pvs = 0;
	squad->highest_combat_status = 0;
	squad->orders_index = NONE;
	squad->next_order_index = NONE;
	squad->next_order_timer = NONE;
	squad->follow_target_unit_index = NONE;
	squad->orders_start_time = NONE;
	squad->last_dynamic_area_update_time = NONE;
	squad->spawn_count = 0;
	squad->orders_in_secondary = false;
	squad->parent_index = squad_definition->parent_index;
	squad->next_sibling_index = NONE;
	squad->runtime_structure_bsp_reference_index = NONE;

	match_assert(THIS_FILE, 1300, squad_definition_get(squad_index) == squad_definition);

	squad->style_bitvector.set_all();
	squad->team_index = squad_definition->team_index;

	if (squad->team_index == 0)
	{
		scenario *scenario = global_scenario_get();
		if (squad_definition->character_palette_index >= 0 && squad_definition->character_palette_index < scenario->ai_character_palette.count)
		{
			tag_reference *character_palette_entry = TAG_BLOCK_GET_ELEMENT(&scenario->ai_character_palette, squad_definition->character_palette_index, tag_reference);

			if (character_palette_entry->index != NONE)
			{
				struct character_definition *character_definition = (struct character_definition *)tag_get(CHARACTER_DEFINITION_TAG, character_palette_entry->index);
				if (character_definition->unit_reference.index != NONE)
				{
					struct unit_definition *unit_definition = (struct unit_definition *)tag_get(UNIT_DEFINITION_TAG, character_definition->unit_reference.index);
					squad->team_index = (char)unit_definition->unit.default_team;
				}
				else if (character_definition->creature_reference.index != NONE)
				{
					struct creature_definition *creature_definition = (struct creature_definition *)tag_get(CREATURE_DEFINITION_TAG, character_definition->creature_reference.index);
					squad->team_index = (char)creature_definition->creature.default_team;
				}

				if (squad->team_index == 0)
				{
					character_general_properties *general_properties = character_definition_general_properties_get(character_palette_entry->index);
					if (general_properties != NULL && general_properties->type >= 0 && general_properties->type < k_actor_type_count)
					{
						squad->team_index = (char)g_actor_type_default_team[general_properties->type];
					}
				}
			}
		}
	}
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
					match_assert(THIS_FILE, 1481, false);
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

	match_assert(THIS_FILE, 1511, vehicle_seat_index);
	match_assert(THIS_FILE, 1512, seat_type != _ai_placement_seat_preference_no_vehicle_bit);

	if (seat_type == _ai_placement_seat_preference_driver_bit ||
		seat_type == _ai_placement_seat_preference_no_driver_bit)
	{
	}
	else if (vehicle_list != NONE)
	{
		scenario_object_palette_entry *palette_entry = TAG_BLOCK_GET_ELEMENT(&scenario->vehicle_palette, vehicle_palette_index, scenario_object_palette_entry);

		while (current_vehicle_index != NONE)
		{
			vehicle_datum *vehicle = (vehicle_datum *)object_get_and_verify_type(current_vehicle_index, _object_mask_vehicle);
			if (match_assert_return(THIS_FILE, 1529, palette_entry)->reference.index == vehicle->definition_index)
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
			match_assert(THIS_FILE, 1555, best_seat_index != NONE);
			result = best_vehicle_index;
			*vehicle_seat_index = best_seat_index;
		}
	}

	return result;
}

void ai_handle_squad_placement(long squad_index)
{
	squad_datum *squad = SQUAD_GET(squad_index);
	struct squad_definition *squad_definition = squad_definition_get(squad_index);

	if (!TEST_FLAG(squad->flags, _squad_runtime_placed_bit))
	{
		squad_group_datum *parent_group = NULL;
		c_static_flags<k_maximum_squad_groups> parents_visited;
		parents_visited.clear();

		SET_FLAG(squad->flags, _squad_runtime_placed_bit, true);

		if (squad_definition->parent_index != NONE)
		{
			parent_group = SQUAD_GROUP_GET(squad_definition->parent_index);
			if (!parent_group->placed)
			{
				ai_handle_squad_group_placement(squad_definition->parent_index, &parents_visited);
			}
		}

		if (squad_definition->initial_orders_index >= 0 && squad_definition->initial_orders_index < global_scenario_get()->ai_orders.count)
		{
			squad_change_orders(squad_index, squad_definition->initial_orders_index, true);
		}
		else if (squad->orders_index == NONE && parent_group != NULL && parent_group->placed && parent_group->orders_index != NONE)
		{
			squad_change_orders(squad_index, parent_group->orders_index, false);
		}
	}

	if (global_structure_bsp != NULL && squad_runtime_within_structure_bsp(squad_index))
	{
		squad_set_runtime_structure_bsp_reference_index(squad_index, global_structure_bsp_index);
	}
	else
	{
		squad_set_runtime_structure_bsp_reference_index(squad_index, NONE);
	}

	squad_update_status(squad_index);
	squads_test_activation();
	clumps_update_state();
}

static void ai_handle_squad_group_placement(long squad_group_index, c_static_flags<k_maximum_squad_groups> *groups_visited)
{
	squad_group_definition *group_definition = squad_group_definition_get(squad_group_index);
	squad_group_datum *group = SQUAD_GROUP_GET(squad_group_index);

	if (!group->placed)
	{
		if (!groups_visited->test(squad_group_index))
		{
			long parent_group_index = match_assert_return(THIS_FILE, 1576, group_definition)->parent_index;
			squad_group_datum *parent_group = NULL;

			group->placed = true;

			if (parent_group_index != NONE)
			{
				parent_group = SQUAD_GROUP_GET(parent_group_index);
				if (!parent_group->placed)
				{
					ai_handle_squad_group_placement(parent_group_index, groups_visited);
				}
			}

			if (group_definition->initial_orders_index >= 0 && group_definition->initial_orders_index < global_scenario_get()->ai_orders.count)
			{
				hierarchical_set_orders(squad_group_index, group_definition->initial_orders_index);
			}
			else if (group->orders_index != NONE && parent_group != NULL && parent_group->placed && parent_group->orders_index != NONE)
			{
				hierarchical_set_orders_helper(squad_group_index, parent_group->orders_index, false);
			}

			groups_visited->set(squad_group_index, true);
		}
	}
	else
	{
		error(_error_category_ai, _error_silent, "AI WARNING: Found squad-hierarchy loop at squad_group %s", group_definition->name);
	}
}

void squad_create(long squad_index, short scripted_starting_location_index, short count, bool callback, bool run_garbage_collection)
{
	if (ai_globals->ai_initialized_for_map)
	{
		squad_datum *squad = SQUAD_GET(squad_index);
		struct squad_definition *squad_definition = squad_definition_get(squad_index);
		match_assert(THIS_FILE, 1770, squad_definition);
		long new_vehicle_list = NONE;
		c_static_flags<k_maximum_starting_locations> available_starting_locations;
		c_static_flags<k_maximum_starting_locations> disallowed_locations;
		short placement_index;
		orders_definition *orders = NULL;
		bool wait_for_emitter = false;

		if (AI_DEBUG_ENABLED(print_placement) && squad_index != NONE)
		{
			console_printf("ai_place %s", squad_definition->name);
		}

		if (scripted_starting_location_index != NONE)
		{
			count = 1;
		}

		if (FLAG(1)) /* always */
		{
			orders = squad_get_orders(squad);
		}

		if (count == NONE)
		{
			switch (game_difficulty_level_get())
			{
			case _campaign_difficulty_level_easy:
			case _campaign_difficulty_level_normal:
				count = match_assert_return(THIS_FILE, 1800, squad_definition)->normal_diff_count;
				break;
			case _campaign_difficulty_level_hard:
				count = (match_assert_return(THIS_FILE, 1805, squad_definition)->normal_diff_count + squad_definition->insane_diff_count) / 2;
				break;
			case _campaign_difficulty_level_impossible:
				count = match_assert_return(THIS_FILE, 1810, squad_definition)->insane_diff_count;
				break;
			default:
				match_vassert(THIS_FILE, 1815, false, "halt()");
				break;
			}
		}
		else
		{
			match_assert(THIS_FILE, 1820, count > 0);
		}

		if (count > squad_definition->starting_locations.count)
		{
			error(_error_silent, "AI WARNING: not enough starting locations for squad %s attemping to place %i actors", squad_definition->name, count);
		}

		squad_reset_starting_locations((short)squad_index, &available_starting_locations);
		disallowed_locations.clear();

		if (scripted_starting_location_index == NONE)
		{
			mark_unusable_starting_locations(squad_index, &disallowed_locations);
		}
		else if (!callback && !starting_location_emitter_is_usable(squad_index, scripted_starting_location_index))
		{
			count = 0;
		}

		for (placement_index = 0; placement_index < count; placement_index++)
		{
			short starting_location_index;
			if (scripted_starting_location_index == NONE)
			{
				starting_location_index = squad_get_actor_starting_location(squad_index, &available_starting_locations, &disallowed_locations);
			}
			else
			{
				starting_location_index = scripted_starting_location_index;
			}

			if (starting_location_index >= 0 && starting_location_index < squad_definition->starting_locations.count)
			{
				actor_starting_location_definition *starting_location = TAG_BLOCK_GET_ELEMENT(&squad_definition->starting_locations, starting_location_index, actor_starting_location_definition);

				long emitter_object_index = NONE;
				if (starting_location->emitter_index != NONE)
				{
					emitter_object_index = emitter_index_get_runtime_object_index(starting_location->emitter_index);
					if (!callback && emitter_object_index != NONE)
					{
						unit_action_request request;
						request.type = _unit_action_emit_ai;
						request.emit_ai.squad_index = (short)squad_index;
						request.emit_ai.starting_location_index = starting_location_index;
						if (unit_action_submit(emitter_object_index, &request))
						{
							wait_for_emitter = true;
						}
					}
				}

				if (!wait_for_emitter)
				{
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
							object_placement_data_new(&placement_data, palette_entry->reference.index, NONE, NULL);
							ai_point_get_position(&starting_location->position, &placement_data.position);
							vectors3d_from_euler_angles2d(&placement_data.forward, &placement_data.up, &starting_location->facing_angles);

							if (starting_location->vehicle_variant_name != 0)
							{
								placement_data.variant_name = starting_location->vehicle_variant_name;
							}
							else if (squad_definition->vehicle_variant_name != 0)
							{
								placement_data.variant_name = squad_definition->vehicle_variant_name;
							}

							seat_index = NONE;
							vehicle_index = object_new(&placement_data);
							if (vehicle_index != NONE)
							{
								vehicle_datum *vehicle = (vehicle_datum *)object_get_and_verify_type(vehicle_index, _object_mask_vehicle);
								vehicle->vehicle.squad_index = squad_index;
								vehicle->vehicle.next_vehicle_index = new_vehicle_list;
								vehicle->vehicle.starting_location_name = starting_location->name.m_id;
								new_vehicle_list = vehicle_index;

								if (squad->team_index == 0)
								{
									struct vehicle_definition *vehicle_definition = (struct vehicle_definition *)tag_get(VEHICLE_DEFINITION_TAG, vehicle->definition_index);
									if (vehicle_definition->unit.default_team != 0)
									{
										squad->team_index = (char)vehicle_definition->unit.default_team;
									}
								}
								else
								{
									vehicle->unit.team_index = squad->team_index;
								}

								simulation_action_object_create(vehicle_index);

								if (starting_location->seat_preference != _ai_placement_seat_preference_no_driver_bit)
								{
									long seat_vehicle_index = NONE;
									seat_index = squad_placement_find_seat(vehicle_index, starting_location->seat_preference, &seat_vehicle_index, NULL);
									if (seat_index != NONE)
									{
										vehicle_index = seat_vehicle_index;
									}
									else
									{
										error(_error_category_ai, _error_silent, "AI ERROR: Unable to find valid seat for spawned vehicle for squad %s starting location %i", squad_definition->name, starting_location_index);
									}
								}
							}
						}

						if (vehicle_index == NONE)
						{
							error(_error_category_ai, _error_silent, "AI ERROR: Unable to find/create a vehicle for squad %s starting location %i", squad_definition->name, starting_location_index);
						}
						else if (TEST_FLAG(squad_definition->flags, _squad_units_not_enterable_by_player_bit))
						{
							unit_datum *unit = (unit_datum *)object_get_and_verify_type(vehicle_index, _object_mask_unit);
							unit->unit.flags.set(_unit_not_enterable_by_player_bit, true);
						}
					}

					if (starting_location->seat_preference != _ai_placement_seat_preference_no_driver_bit)
					{
						long actor_index = squad_place_actor((short)squad_index, starting_location_index, emitter_object_index, run_garbage_collection);
						if (actor_index != NONE)
						{
							squad->spawn_count += 1;
							if (orders != NULL)
							{
								actor_handle_order_change(actor_index, orders);
							}

							if (vehicle_index != NONE && seat_index != NONE)
							{
								actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
								unit_action_request request;
								request.type = _unit_action_vehicle_enter;
								request.vehicle_enter.vehicle_index = vehicle_index;
								request.vehicle_enter.seat_index = seat_index;
								request.vehicle_enter.immediate = true;
								request.vehicle_enter.force_entry = false;

								if (unit_action_submit(actor->meta.unit_index, &request))
								{
									vehicle_datum *vehicle = (vehicle_datum *)object_get_and_verify_type(vehicle_index, _object_mask_vehicle);
									vehicle->unit.team_index = actor->meta.team_index;
								}
								else
								{
									error(_error_category_ai, _error_silent, "AI ERROR: Vehicle entry failed for squad %s starting location %i", squad_definition->name, starting_location_index);
								}
							}

							squad_run_placement_script(actor_index, squad_index, starting_location_index);
						}
						else
						{
							error(_error_silent, "AI WARNING: Failed to create an actor in squad %s", squad_definition->name);
						}
					}
				}
			}
			else if (squad_definition->starting_locations.count < 1)
			{
				error(_error_silent, "AI WARNING: Squad %s has no starting locations", squad_definition->name);
			}
			else
			{
				error(_error_silent, "AI WARNING: Failed to pick a firing position for squad %s", squad_definition->name);
			}
		}

		if (new_vehicle_list != NONE)
		{
			long current_vehicle_index = new_vehicle_list;
			while (current_vehicle_index != NONE)
			{
				long vehicle_index = current_vehicle_index;
				vehicle_datum *vehicle = (vehicle_datum *)object_get_and_verify_type(vehicle_index, _object_mask_vehicle);
				current_vehicle_index = vehicle->vehicle.next_vehicle_index;
				squad_add_vehicle(squad_index, vehicle_index);
			}
		}

		if (!wait_for_emitter)
		{
			ai_handle_squad_placement(squad_index);
		}
	}
}

static long emitter_index_get_runtime_object_index(short emitter_index)
{
	long result = NONE;
	c_object_iterator<vehicle_datum> vehicle_iterator;
	vehicle_iterator.begin(_object_mask_vehicle, 0);

	while (vehicle_iterator.next())
	{
		vehicle_datum *vehicle = vehicle_iterator.get_datum();
		long scenario_object_index;
		if (vehicle->object.object_identifier.find_scenario_object(&scenario_object_index) != NULL && scenario_object_index == emitter_index)
		{
			result = vehicle_iterator.get_index();
			break;
		}
	}

	return result;
}

static bool starting_location_emitter_is_usable(long squad_index, short starting_location_index)
{
	struct squad_definition *squad_definition = squad_definition_get(squad_index);
	bool result = true;

	if (starting_location_index >= 0 && starting_location_index < match_assert_return(THIS_FILE, 1718, squad_definition)->starting_locations.count)
	{
		actor_starting_location_definition *starting_location = TAG_BLOCK_GET_ELEMENT(&squad_definition->starting_locations, starting_location_index, actor_starting_location_definition);

		if (starting_location->emitter_index != NONE)
		{
			long emitter_unit_index = emitter_index_get_runtime_object_index(starting_location->emitter_index);
			if (emitter_unit_index != NONE)
			{
				result = emitter_is_usable(emitter_unit_index);
			}
			else
			{
				result = false;
			}
		}
	}

	return result;
}

static bool emitter_is_usable(long vehicle_index)
{
	bool result = true;
	vehicle_datum *vehicle = (vehicle_datum *)object_get_and_verify_type(vehicle_index, _object_mask_vehicle);

	if (vehicle->object.damage_flags.test(_object_dead_bit))
	{
		result = false;
	}
	else if (unit_action_executing(vehicle_index, _unit_action_emit_ai))
	{
		result = false;
	}

	return result;
}

static void mark_unusable_starting_locations(long squad_index, c_static_flags<k_maximum_starting_locations> *disallowed_locations)
{
	struct squad_definition *squad_definition = squad_definition_get(squad_index);
	match_assert(THIS_FILE, 1744, squad_definition);

	for (short starting_location_index = 0; starting_location_index < squad_definition->starting_locations.count; starting_location_index++)
	{
		actor_starting_location_definition *starting_location = TAG_BLOCK_GET_ELEMENT(&squad_definition->starting_locations, starting_location_index, actor_starting_location_definition);

		if (starting_location->emitter_index != NONE)
		{
			long emitter_unit_index = emitter_index_get_runtime_object_index(starting_location->emitter_index);
			if (emitter_unit_index == NONE || !emitter_is_usable(emitter_unit_index))
			{
				disallowed_locations->set(starting_location_index, true);
			}
		}
	}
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
		match_assert(THIS_FILE, 2114, DATUM_INDEX_TO_ABSOLUTE_INDEX(current_vehicle->vehicle.squad_index) == DATUM_INDEX_TO_ABSOLUTE_INDEX(squad_index));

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

static void squad_run_placement_script(long actor_index, long squad_index, short starting_location_index)
{
	struct squad_definition *squad_definition = squad_definition_get(squad_index);
	scenario *scenario = global_scenario_get();
	short script_index = NONE;

	actor_starting_location_definition *starting_location = TAG_BLOCK_GET_ELEMENT(&squad_definition->starting_locations, starting_location_index, actor_starting_location_definition);

	if (match_assert_return(THIS_FILE, 2180, starting_location)->placement_script_index >= 0 &&
		starting_location->placement_script_index < scenario->hs_scripts.count &&
		csstrnlen(starting_location->placement_script_name, 32) > 0)
	{
		hs_script *script = TAG_BLOCK_GET_ELEMENT(&scenario->hs_scripts, starting_location->placement_script_index, hs_script);
		if (script->script_type == _hs_script_command_script)
		{
			script_index = starting_location->placement_script_index;
		}
	}

	if (script_index == NONE &&
		squad_definition->placement_script_index >= 0 &&
		squad_definition->placement_script_index < scenario->hs_scripts.count &&
		csstrnlen(squad_definition->placement_script_name, 32) > 0)
	{
		hs_script *script = TAG_BLOCK_GET_ELEMENT(&scenario->hs_scripts, squad_definition->placement_script_index, hs_script);
		if (script->script_type == _hs_script_command_script)
		{
			script_index = squad_definition->placement_script_index;
		}
	}

	if (script_index != NONE)
	{
		cs_attach_command_script(actor_index, script_index);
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
			error(
				_error_category_design,
				_error_silent,
				"AI ERROR: Placement script %s not found for squad %s",
				squad_def->placement_script_name,
				squad_def->name);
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
				error(
					_error_category_design,
					_error_silent,
					"AI ERROR: Placement script %s not found for squad %s, starting location %i",
					squad_def->placement_script_name,
					squad_def->name,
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
	long activation_test_time = game_seconds_to_ticks_round(1.0f);
	struct structure_bsp *structure_bsp = global_structure_bsp_get();
	unsigned long const *cluster_pvs = game_get_cluster_pvs();

	squad_iterator iterator;
	squad_iterator_new(&iterator);
	squad_datum *squad;
	while ((squad = squad_iterator_next(&iterator)) != NULL)
	{
		bool squad_should_be_active = false;
		if (squad_get_runtime_structure_bsp_reference_index(iterator.index) == global_structure_bsp_index)
		{
			squad_should_be_active |= TEST_FLAG(squad->flags, _squad_runtime_force_active_bit);
#ifdef DEBUG
			if (force_active_in_editor)
			{
				squad_should_be_active |= game_in_editor();
			}
#endif
			squad_should_be_active |= AI_DEBUG_ENABLED(force_all_active);

			if (!squad_should_be_active || squad->last_active_time == NONE)
			{
				squad_should_be_active |= squad_test_activation_cluster_bit_vector(iterator.index, MAXIMUM_CLUSTERS_PER_STRUCTURE, cluster_pvs);
			}

			if (!squad_should_be_active)
			{
				orders_definition *orders = squad_get_orders(squad);
				if (orders != NULL)
				{
					squad_should_be_active = TEST_FLAG(orders->flags, _order_always_active);
				}
			}

			if (squad_should_be_active)
			{
				squad->ticks_outside_of_pvs = 0;
			}
			else
			{
				squad->ticks_outside_of_pvs += activation_test_time;
			}

			if (!squad_should_be_active &&
				squad->ticks_outside_of_pvs < game_seconds_integer_to_ticks(20) &&
				squad_valid_orders(squad))
			{
				squad_area_iterator area_iterator;
				squad_area_iterator_new(&area_iterator, (short)iterator.index, 0xf, _squad_area_any);
				while (squad_area_iterator_next(&area_iterator) != NONE && !squad_should_be_active)
				{
					struct zone_definition *zone_definition = zone_definition_get(area_iterator.zone_index);
					area_definition *area = TAG_BLOCK_GET_ELEMENT(&zone_definition->areas, area_iterator.area_index, area_definition);
					squad_should_be_active |= bit_vector_and(structure_bsp->clusters.count, cluster_pvs, area->cluster_occupancy_bitvector, NULL);
				}
			}
		}

		if (squad_should_be_active)
		{
			squad->remain_active_timer = (short)game_seconds_to_ticks_round(5.0f);
			if (!TEST_FLAG(squad->flags, _squad_runtime_active_bit))
			{
				squad_activate(iterator.index);
			}
		}
		else if (TEST_FLAG(squad->flags, _squad_runtime_active_bit) && squad->remain_active_timer > activation_test_time)
		{
			squad->remain_active_timer -= activation_test_time;
		}
		else if (TEST_FLAG(squad->flags, _squad_runtime_active_bit))
		{
			squad_deactivate(iterator.index);
		}
	}

	{
		long next_actor_index = ai_globals->first_squadless_actor_index;
		long time = game_time_get();
		while (next_actor_index != NONE)
		{
			actor_datum *actor = DATUM_GET(actor_data, next_actor_index, actor_datum);
			bool should_be_active = false;
			long squadless_actor_index = next_actor_index;
			next_actor_index = actor->meta.next_actor_index;

			match_assert(THIS_FILE, 2473, actor->meta.squadless);

			if (actor_runtime_within_structure_bsp(squadless_actor_index))
			{
				should_be_active = actor_test_activation_cluster_bit_vector(squadless_actor_index, MAXIMUM_CLUSTERS_PER_STRUCTURE, cluster_pvs);
				if (should_be_active)
				{
					actor->meta.last_in_pvs_time = time;
				}
				else if (actor->meta.active &&
					(time - actor->meta.last_in_pvs_time) < game_seconds_to_ticks_round(15.0f) &&
					actor_path_executing(squadless_actor_index))
				{
					real_point3d world_position;
					location destination_location;
					ai_point_get_position(&actor->control.path.destination.point, &world_position);
					ai_find_location(&world_position, &destination_location);
					if (destination_location.cluster_index != NONE)
					{
						match_assert(THIS_FILE, 2494, (destination_location.cluster_index >= 0) && (destination_location.cluster_index < MAXIMUM_CLUSTERS_PER_STRUCTURE));
						should_be_active = BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 2495, cluster_pvs), destination_location.cluster_index);
					}
				}
			}

			actor_set_active(squadless_actor_index, should_be_active);
		}
	}
}

static bool squad_test_activation_cluster_bit_vector(long squad_index, long bit_vector_size, unsigned long const *bit_vector)
{
	bool result = false;
	structure_bsp *structure_bsp = global_structure_bsp_get();
	squad_datum *squad = SQUAD_GET(squad_index);

	match_assert(THIS_FILE, 2519, structure_bsp->clusters.count <= bit_vector_size);

	long actor_index = squad->first_actor_index;
	while (actor_index != NONE)
	{
		actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
		result = actor_test_activation_cluster_bit_vector(actor_index, bit_vector_size, bit_vector);
		if (result)
		{
			break;
		}
		actor_index = actor->meta.next_actor_index;
	}

	return result;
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
	squad_datum *child_squad;
	squad_group_datum *group = SQUAD_GROUP_GET(squad_group_index);
	bool enemy_visible = false;
	short count = 0;
	short in_combat_count = 0;

	group->highest_combat_status = 0;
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
			short new_order_index = NONE;
			short dialogue = NONE;
			short delay;

			if (group->next_order_index != NONE)
			{
				if (group->next_order_timer <= 0)
				{
					new_order_index = group->next_order_index;
					dialogue = group->next_order_dialogue_type;
				}
			}
			else
			{
				new_order_index = order_next_order(NONE, squad_group_index, group->orders_index, &delay, &dialogue);
				if (new_order_index != NONE && delay > 0)
				{
					group->next_order_index = new_order_index;
					group->next_order_timer = delay;
					group->next_order_dialogue_type = dialogue;
					new_order_index = NONE;
					dialogue = NONE;
				}
			}

			if (new_order_index != NONE)
			{
				child_order_index = new_order_index;
				squad_group_debug_print_orders(squad_group_index, (short)child_order_index);
				squad_group_change_order(squad_group_index, (short)child_order_index, true);
				if (dialogue != NONE)
				{
					squad_group_say(dialogue, squad_group_index);
				}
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
		if (TEST_FLAG(squad->flags, _squad_runtime_orders_locked_bit) && squad->orders_index != NONE && order_locked(squad->orders_index))
		{
		}
		else
		{
			squad_change_orders(squad_index, (short)forced_order_index, false);
			changed = true;
		}
	}

	if (!changed && TEST_FLAG(squad->flags, _squad_runtime_orders_locked_bit) && squad->orders_index != NONE)
	{
		short new_order_index = NONE;
		short dialogue = NONE;
		short delay;

		if (squad->next_order_index != NONE)
		{
			if (squad->next_order_timer <= 0)
			{
				new_order_index = squad->next_order_index;
				dialogue = squad->next_order_dialogue_type;
			}
		}
		else
		{
			new_order_index = order_next_order(squad_index, NONE, squad->orders_index, &delay, &dialogue);
			if (new_order_index != NONE && delay > 0)
			{
				squad->next_order_index = new_order_index;
				squad->next_order_timer = delay;
				squad->next_order_dialogue_type = dialogue;
				new_order_index = NONE;
				dialogue = NONE;
			}
		}

		if (new_order_index != NONE)
		{
			squad_debug_print_orders(squad_index, new_order_index);
			squad_change_orders(squad_index, new_order_index, true);
			if (dialogue != NONE)
			{
				squad_say(dialogue, squad_index);
			}
		}
	}

	if (squad->next_order_index == NONE && !squad->orders_in_secondary)
	{
		orders_definition *orders = squad_get_orders(squad);
		if (orders != NULL && orders->secondary_area_set.count > 0 && orders->secondary_set_triggers.count > 0)
		{
			bool triggered;
			short hit_count;
			secondary_set_triggers *secondary_set_trigger = TAG_BLOCK_GET_ELEMENT(&orders->secondary_set_triggers, 0, secondary_set_triggers);
			triggered = false;
			hit_count = 0;
			short needed_count;

			if (secondary_set_trigger->combination_rule == _trigger_combination_rule_or)
			{
				needed_count = 1;
			}
			else
			{
				needed_count = (short)secondary_set_trigger->triggers.count;
			}

			for (short trigger_index = 0; trigger_index < secondary_set_trigger->triggers.count; trigger_index++)
			{
				order_trigger_reference *trigger_reference = TAG_BLOCK_GET_ELEMENT(&secondary_set_trigger->triggers, trigger_index, order_trigger_reference);

				if (trigger_reference->trigger_index != NONE)
				{
					bool result = trigger_test(trigger_reference->trigger_index, squad_index, NONE);
					if (result != TEST_FLAG(trigger_reference->flags, _order_trigger_reference_inverted_bit))
					{
						hit_count++;
						if (hit_count >= needed_count)
						{
							triggered = true;
							break;
						}
					}
				}
			}

			if (triggered)
			{
				short say_type = order_dialogue_type_convert(secondary_set_trigger->dialogue_type);
				squad->orders_in_secondary = true;

				squad_actor_iterator iterator;
				squad_actor_iterator_new(&iterator, squad_index);
				actor_datum *actor;
				while ((actor = squad_actor_iterator_next(&iterator)) != NULL)
				{
					actor_handle_order_change(iterator.index, orders);
				}

				if (say_type != NONE)
				{
					squad_say(say_type, squad_index);
				}
			}
		}
	}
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
			actor_handle_order_change(iterator.index, orders);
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
				tag_reference *style_palette_entry = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_style_palette, orders->style, tag_reference);
				if (style_palette_entry->index != NONE)
				{
					style_definition *style = (style_definition *)tag_get(STYLE_DEFINITION_TAG, style_palette_entry->index);
					squad->style_bitvector = style->behavior_flags;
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
				long last_clump_index = NONE;
				squad_actor_iterator_new(&iterator, squad_index);
				while ((actor = squad_actor_iterator_next(&iterator)) != NULL)
				{
					if (actor->meta.clump_index != NONE && actor->meta.clump_index != last_clump_index)
					{
						clump_reset_state(actor->meta.clump_index);
						clump_update_behavior_state(actor->meta.clump_index);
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
		while (cur_index != NONE)
		{
			squad_group_datum *child_group = SQUAD_GROUP_GET(cur_index);
			if (child_group->placed)
			{
				hierarchical_set_orders_helper(cur_index, order_index, false);
			}
			cur_index = child_group->next_sibling_index;
		}

		long child_index = squad_group->first_leaf_child_index;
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
	bool any_combat;
	squad_datum *sq = SQUAD_GET(squad_index);
	bool non_traitors_visible = false;
	any_combat = false;
	bool had_visible_enemies = false;

	SET_FLAG(sq->flags, _squad_runtime_sighted_enemy_bit, false);
	sq->current_in_combat_count = 0;
	sq->current_swarm_count = 0;
	sq->current_count = 0;
	sq->current_strength_fraction = 0.0f;
	sq->highest_combat_status = 0;

	squad_actor_iterator iterator;
	squad_actor_iterator_new(&iterator, squad_index);
	actor_datum *actor;
	while ((actor = squad_actor_iterator_next(&iterator)) != NULL)
	{
		real strength = 0.0f;
		short count;

		if (actor->meta.unit_index != NONE)
		{
			unit_datum *unit = (unit_datum *)object_get_and_verify_type(actor->meta.unit_index, _object_mask_unit);
			strength = unit->object.body_vitality;
			count = 1;
		}
		else if (actor->meta.swarm_index != NONE)
		{
			swarm_datum *swarm = DATUM_GET(swarm_data, actor->meta.swarm_index, swarm_datum);
			strength = ((real)swarm->member_count) / (real)swarm->original_member_count;
			count = swarm->member_count;
		}
		else
		{
			match_vassert(THIS_FILE, 3252, false, "invalid actor->meta data");
		}

		sq->current_count += count;
		sq->current_swarm_count += count * actor->meta.swarm;
		sq->current_strength_fraction += strength;
		sq->current_in_combat_count += count * actor_in_combat(iterator.index);

		if (actor->target.target_prop_index != NONE)
		{
			prop_ref_datum *target_pref = DATUM_GET(prop_ref_data, actor->target.target_prop_index, prop_ref_datum);
			if (!game_team_is_ally(actor->meta.team_index, prop_get(target_pref->prop_index)->team_index))
			{
				non_traitors_visible = true;
			}

			if (actor_in_combat(iterator.index))
			{
				any_combat = true;
			}

			if (actor->state.had_visible_enemy)
			{
				had_visible_enemies = true;
			}

			if (actor->state.combat_status > sq->highest_combat_status)
			{
				sq->highest_combat_status = (char)actor->state.combat_status;
			}

			if (actor->state.combat_status >= _actor_combat_status_visible)
			{
				SET_FLAG(sq->flags, _squad_runtime_sighted_enemy_bit, true);
			}
		}
	}

	if (non_traitors_visible)
	{
		SET_FLAG(sq->flags, _squad_runtime_enemy_visible_bit, false);
	}

	if (sq->original_count > 0)
	{
		sq->current_strength_fraction = MAX(0.0f, sq->current_strength_fraction / (real)sq->original_count);
	}

	SET_FLAG(sq->flags, _squad_runtime_status_dirty_bit, false);

	{
		squad_actor_iterator iterator;
		squad_actor_iterator_new(&iterator, squad_index);
		sq->mean_position = *global_origin3d;

		actor_datum *actor;
		while ((actor = squad_actor_iterator_next(&iterator)) != NULL)
		{
			add_vectors3d((real_vector3d *)&actor->input.position.body_position, (real_vector3d *)&sq->mean_position, (real_vector3d *)&sq->mean_position);
		}
		/* an original bug: multiplied by the count, not divided; only right for a squad of one */
		scale_vector3d((real_vector3d *)&sq->mean_position, (real)sq->current_count, (real_vector3d *)&sq->mean_position);
	}

	if (squad_valid_orders(sq))
	{
		orders_definition *orders = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_orders, sq->orders_index, orders_definition);

		if (TEST_FLAG(orders->flags, _order_follow_player) ||
			(TEST_FLAG(orders->flags, _order_follow_squad) && orders->follow_squad_index != NONE))
		{
			if (sq->last_dynamic_area_update_time == NONE ||
				game_ticks_to_seconds((real)(game_time_get() - sq->last_dynamic_area_update_time)) > 2.0f)
			{
				calculate_dynamic_areas(squad_index, sq->orders_index);
			}
		}
	}
}

void major_upgrade_chance(long character_definition_index, short upgrade_type, bool *force_major, bool *is_random, real *random_chance)
{
	character_placement_properties *placement_properties = character_definition_placement_properties_get(character_definition_index);
	if (placement_properties != NULL)
	{
		short difficulty = game_difficulty_level_get();

		match_assert(THIS_FILE, 3391, force_major && is_random && random_chance);
		match_assert(THIS_FILE, 3392, (difficulty >= 0) && (difficulty < k_campaign_difficulty_levels_count));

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

static long squad_place_actor(short squad_index, short starting_location_index, long emitter_object_index, bool run_garbage_collection)
{
	long res = NONE;
	actor_starting_location_definition *starting_loc;
	tag_reference *palette_entry;
	struct scenario *scenario;
	struct squad_definition *squad_definition;
	actor_starting_location_definition *starting_location;
	short character_palette_index;

	if (starting_location_index != NONE)
	{
		scenario = global_scenario_get();
		squad_definition = squad_definition_get(squad_index);
		starting_location = TAG_BLOCK_GET_ELEMENT(&squad_definition->starting_locations, starting_location_index, actor_starting_location_definition);

		if (match_assert_return(THIS_FILE, 3465, starting_location)->character_palette_index != NONE)
		{
			character_palette_index = starting_location->character_palette_index;
		}
		else
		{
			character_palette_index = squad_definition->character_palette_index;
		}

		if (character_palette_index < 0 || character_palette_index >= scenario->ai_character_palette.count)
		{
#ifdef DEBUG
			error(_error_silent, "AI WARNING: cannot spawn actors in %s because the character specified for this squad is NONE or invalid", squad_definition->name);
#endif
		}
		else
		{
			palette_entry = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_character_palette, character_palette_index, tag_reference);

			if (palette_entry->index != NONE)
			{
				starting_loc = NULL;
				actor_starting_location_definition temp_location;

				if (emitter_object_index != NONE)
				{
					object_marker marker;
					if (object_get_markers_by_string_id(emitter_object_index, _string_id_emitter, &marker, 1) > 0)
					{
						temp_location = *starting_location;
						temp_location.position.point = marker.matrix.position;
						temp_location.position.reference_frame = NONE;
						euler_angles2d_from_vector3d(&temp_location.facing_angles, &marker.matrix.forward);
						starting_loc = &temp_location;
					}
				}

				if (starting_loc == NULL)
				{
					starting_loc = starting_location;
				}

				if (run_garbage_collection)
				{
					objects_garbage_collection();
				}

				long actor_index = actor_place(palette_entry->index, squad_index, starting_loc, true);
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
	real squad_offset;
	real global_offset = -ai_globals->major_upgrade_error / 3.0f;
	squad_offset = -squad->major_upgrade_error / 1.0f;
	real current_adjustment = (fabs(global_offset) > fabs(squad_offset)) ? global_offset : squad_offset;
	real random_val = _real_random(get_random_seed_address(), "major-upgrade", THIS_FILE, 0xde5);
	bool upgrade = random_val < upgrade_chance + current_adjustment;
	real upgrade_error = (real)upgrade - upgrade_chance;

	squad->major_upgrade_error += upgrade_error;
	ai_globals->major_upgrade_error += upgrade_error;

	if (AI_DEBUG_ENABLED(print_major_upgrade))
	{
		console_printf(csnzprintf(
			temporary,
			256,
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

static short squad_get_actor_starting_location(long squad_index, c_static_flags<k_maximum_starting_locations> *available_flags, c_static_flags<k_maximum_starting_locations> *unusable_flags)
{
	short result = NONE;
	struct squad_definition *squad_definition = squad_definition_get(squad_index);
	short free_count;
	short top_priority = NONE;
	short num_highest_priority_types = 0;
	free_count = 0;
	short num_unusable = 0;
	match_assert(THIS_FILE, 3608, squad_definition);

	for (short starting_location_index = 0; starting_location_index < squad_definition->starting_locations.count; starting_location_index++)
	{
		if (unusable_flags->test(starting_location_index))
		{
			num_unusable++;
		}
		else if (available_flags->test(starting_location_index))
		{
			actor_starting_location_definition *starting_location = TAG_BLOCK_GET_ELEMENT(&squad_definition->starting_locations, starting_location_index, actor_starting_location_definition);
			short priority = starting_location_get_priority(starting_location);
			free_count++;

			if (priority > top_priority)
			{
				top_priority = priority;
				num_highest_priority_types = 1;
			}
			else if (priority == top_priority)
			{
				num_highest_priority_types++;
			}
		}
	}

	if (num_unusable == squad_definition->starting_locations.count)
	{
		result = NONE;
	}
	else if (free_count == 0 && squad_definition->starting_locations.count > 0)
	{
		available_flags->set_range(squad_definition->starting_locations.count);
		return squad_get_actor_starting_location(squad_index, available_flags, unusable_flags);
	}
	else if (num_highest_priority_types == 0)
	{
	}
	else
	{
		short chosen_index;
		if (num_highest_priority_types > 1)
		{
			chosen_index = _random_range(get_random_seed_address(), "ai-starting-location", THIS_FILE, 0xe48, 0, num_highest_priority_types);
		}
		else
		{
			match_assert(THIS_FILE, 3660, num_highest_priority_types == 1);
			chosen_index = 0;
		}

		short priority_index = 0;
		for (short starting_location_index = 0; starting_location_index < squad_definition->starting_locations.count; starting_location_index++)
		{
			if (available_flags->test(starting_location_index) && !unusable_flags->test(starting_location_index))
			{
				actor_starting_location_definition *starting_location = TAG_BLOCK_GET_ELEMENT(&squad_definition->starting_locations, starting_location_index, actor_starting_location_definition);
				if (starting_location_get_priority(starting_location) == top_priority)
				{
					if (priority_index == chosen_index)
					{
						result = starting_location_index;
						available_flags->set(result, false);
						break;
					}
					priority_index++;
				}
			}
		}
	}

	return result;
}

static short starting_location_get_priority(actor_starting_location_definition *starting_location)
{
	short result;
	if (TEST_FLAG(starting_location->flags, _actor_starting_location_always_place_bit))
	{
		result = 100;
	}
	else
	{
		result = starting_location->seat_preference;
	}
	return result;
}

static void squad_reset_starting_locations(short squad_index, c_static_flags<k_maximum_starting_locations> *available_flags)
{
	struct squad_definition *squad_definition = squad_definition_get(squad_index);
	available_flags->set_range(match_assert_return(THIS_FILE, 3698, squad_definition)->starting_locations.count);
}

bool squad_force_activate(long squad_index)
{
	squad_datum *squad = SQUAD_GET(squad_index);
	squad->remain_active_timer = (short)game_seconds_to_ticks_round(5.0f);
	return squad_activate(squad_index);
}

static bool squad_activate(long squad_index)
{
	squad_datum *squad = SQUAD_GET(squad_index);

	if (squad_get_runtime_structure_bsp_reference_index(squad_index) == global_structure_bsp_index)
	{
		if (!TEST_FLAG(squad->flags, _squad_runtime_active_bit))
		{
			squad_actor_iterator iterator;
			squad_actor_iterator_new(&iterator, squad_index);
			actor_datum *actor;
			while ((actor = squad_actor_iterator_next(&iterator)) != NULL)
			{
				if (!actor_set_active(iterator.index, true))
				{
					actor->meta.target_squad_index = squad_index;
					squad_detach_actor(iterator.index, false);
					squadless_attach_actor(iterator.index);
				}
			}
		}

		squad->last_active_time = game_time_get();
		SET_FLAG(squad->flags, _squad_runtime_active_bit, true);
	}
	else
	{
		error(_error_silent, "WARNING: Trying to activate a squad in the wrong BSP!");
	}

	return TEST_FLAG(squad->flags, _squad_runtime_active_bit);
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
	SET_FLAG(squad->flags, _squad_runtime_active_bit, false);

	squad_actor_iterator iterator;
	squad_actor_iterator_new(&iterator, squad_index);
	actor_datum *actor;
	while ((actor = squad_actor_iterator_next(&iterator)) != NULL)
	{
		if (actor->meta.active)
		{
			actor_set_active(iterator.index, false);
		}
	}
}

static void squad_group_activate(long squad_group_index)
{
	squad_group_datum *squad_group = SQUAD_GROUP_GET(squad_group_index);
	squad_group->active = true;
}

void squad_attach_actor(long actor_index, short squad_index, bool has_previous_team)
{
	if (ai_globals->ai_initialized_for_map)
	{
		actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
		squad_datum *squad = SQUAD_GET(squad_index);

		match_assert(THIS_FILE, 3811, actor->meta.squad_index==NONE);

		if (actor_runtime_within_structure_bsp(actor_index))
		{
			if (squad_get_runtime_structure_bsp_reference_index(squad_index) != global_structure_bsp_index_get())
			{
				squad_actor_iterator iterator;
				squad_actor_iterator_new(&iterator, squad_index);
				actor_datum *existing_actor;
				while ((existing_actor = squad_actor_iterator_next(&iterator)) != NULL)
				{
					existing_actor->meta.target_squad_index = squad_index;
					squad_detach_actor(iterator.index, false);
					squadless_attach_actor(iterator.index);
				}
				squad_set_runtime_structure_bsp_reference_index(squad_index, global_structure_bsp_index);
			}

			if (actor->meta.active && !TEST_FLAG(squad->flags, _squad_runtime_active_bit))
			{
				squad_activate(squad_index);
			}
		}

		actor->meta.target_squad_index = NONE;
		actor->meta.next_actor_index = squad->first_actor_index;
		squad->first_actor_index = actor_index;
		actor->meta.squad_index = squad_index;
		actor_set_active(actor_index, TEST_FLAG(squad->flags, _squad_runtime_active_bit));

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
		SET_FLAG(squad->flags, _squad_runtime_status_dirty_bit, true);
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
				match_assert(THIS_FILE, 3894, *actor_index_reference!=NONE);
			}

			*actor_index_reference = actor->meta.next_actor_index;

			if (!died)
			{
				match_assert(THIS_FILE, 3904, squad->original_count > 0);
				squad->original_count = squad->original_count - 1;
			}

			actor->meta.next_actor_index = NONE;
			actor->meta.squad_index = NONE;
			SET_FLAG(squad->flags, _squad_runtime_status_dirty_bit, true);
		}
	}
}

void squadless_attach_actor(long actor_index)
{
	if (ai_globals->ai_initialized_for_map)
	{
		actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
		match_assert(THIS_FILE, 3927, actor->meta.squad_index==NONE);
		match_assert(THIS_FILE, 3928, !actor->meta.squadless);

		actor->meta.next_actor_index = ai_globals->first_squadless_actor_index;
		ai_globals->first_squadless_actor_index = actor_index;
		actor->meta.squadless = true;
		actor->meta.last_in_pvs_time = game_time_get();
		actor_flush_position_indices(actor_index, false);
	}
}

void squadless_detach_actor(long actor_index)
{
	if (ai_globals->ai_initialized_for_map)
	{
		actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
		match_assert(THIS_FILE, 3952, actor->meta.squadless);
		match_assert(THIS_FILE, 3953, actor->meta.squad_index == NONE);

		long *actor_index_reference;
		for (actor_index_reference = &ai_globals->first_squadless_actor_index;
			*actor_index_reference != actor_index;
			actor_index_reference = &(DATUM_GET(actor_data, *actor_index_reference, actor_datum))->meta.next_actor_index)
		{
			match_assert(THIS_FILE, 3964, *actor_index_reference!=NONE);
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
		vehicle_datum *child_vehicle = (vehicle_datum *)object_get_and_verify_type(child_vehicle_index, _object_mask_vehicle);
		vehicle_definition *child_vehicle_definition = (vehicle_definition *)tag_get(VEHICLE_DEFINITION_TAG, child_vehicle->definition_index);

		long parent_vehicle_index = parent_squad->first_vehicle_index;
		while (parent_vehicle_index != NONE)
		{
			match_assert(THIS_FILE, 4005, child_vehicle_definition);
			long vehicle_index = NONE;
			vehicle_datum *parent_vehicle = (vehicle_datum *)object_get_and_verify_type(parent_vehicle_index, _object_mask_vehicle);
			short seat_type = (child_vehicle_definition->vehicle.vehicle_size != 0) ? _ai_placement_seat_preference_large_cargo_bit : _ai_placement_seat_preference_small_cargo_bit;
			short seat_index = squad_placement_find_seat(parent_vehicle_index, seat_type, &vehicle_index, NULL);

			if (seat_index != NONE)
			{
				match_assert(THIS_FILE, 4016, vehicle_index != NONE);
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

	squad_actor_iterator iterator;
	squad_actor_iterator_new(&iterator, child_squad_index);
	actor_datum *actor;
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
					match_assert(THIS_FILE, 4079, vehicle_index != NONE);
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

short squad_get_runtime_structure_bsp_reference_index(long squad_index)
{
	squad_datum *squad = SQUAD_GET(squad_index);
	return squad->runtime_structure_bsp_reference_index;
}

bool squad_runtime_within_structure_bsp(long squad_index)
{
	bool found = false;
	squad_actor_iterator iterator;
	squad_actor_iterator_new(&iterator, squad_index);

	while (squad_actor_iterator_next(&iterator) != NULL)
	{
		if (actor_runtime_within_structure_bsp(iterator.index))
		{
			found = true;
			break;
		}
	}

	if (!found)
	{
		long actor_index = ai_globals->first_squadless_actor_index;
		while (actor_index != NONE)
		{
			actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
			match_assert(THIS_FILE, 4139, actor->meta.squadless);
			if (actor->meta.target_squad_index == squad_index && actor_runtime_within_structure_bsp(actor_index))
			{
				found = true;
				break;
			}
			actor_index = actor->meta.next_actor_index;
		}
	}

	return found;
}

void squad_set_runtime_structure_bsp_reference_index(long squad_index, short bsp_index)
{
	squad_datum *squad = SQUAD_GET(squad_index);
	squad->runtime_structure_bsp_reference_index = bsp_index;
}

bool squad_starting_within_structure_bsp(long squad_index, structure_bsp *structure)
{
	real_point3d position;
	bool result = true;
	squad_definition *squad_def = squad_definition_get(squad_index);
	match_assert(THIS_FILE, 4171, squad_def);

	for (short starting_location_index = 0; starting_location_index < squad_def->starting_locations.count; starting_location_index++)
	{
		actor_starting_location_definition *starting_location = TAG_BLOCK_GET_ELEMENT(&squad_def->starting_locations, starting_location_index, actor_starting_location_definition);

		ai_point_get_position(&starting_location->position, &position);
		point_from_line3d(&position, global_up3d, 0.05f, &position);

		if (bsp3d_test_point(
			&(TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 4179, structure)->collision_bsp, 0, collision_bsp))->bsp3d,
			0,
			&position) == NONE)
		{
			result = false;
			break;
		}
	}

	return result;
}

void calculate_dynamic_areas(long squad_index, long order_index)
{
	squad_datum *squad = SQUAD_GET(squad_index);
	orders_definition *orders = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_orders, order_index, orders_definition);
	real nearest = k_real_max;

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
		real nearest_distance = k_real_max;
		struct scenario *scenario = global_scenario_get();
		real_point3d object_position;

		squad->num_dynamic_areas = 0;
		object_get_origin(squad->follow_target_unit_index, &object_position);

		tag_block *zone_set;
		if (squad->orders_in_secondary)
		{
			zone_set = &orders->secondary_area_set;
		}
		else
		{
			zone_set = &orders->primary_area_set;
		}
		if (zone_set->count > 0)
		{
			for (short area_ref_index = 0; area_ref_index < zone_set->count && squad->num_dynamic_areas < MAXIMUM_DYNAMIC_AREAS_PER_SQUAD; area_ref_index++)
			{
				orders_area_reference_definition *area_ref = !squad->orders_in_secondary ?
					TAG_BLOCK_GET_ELEMENT(&orders->primary_area_set, area_ref_index, orders_area_reference_definition) :
					TAG_BLOCK_GET_ELEMENT(&orders->secondary_area_set, area_ref_index, orders_area_reference_definition);

				if (area_ref->zone_index >= 0 && area_ref->zone_index < scenario->ai_zones.count)
				{
					zone_definition *zone = zone_definition_get(area_ref->zone_index);
					if (area_ref->area_index >= 0 && area_ref->area_index < zone->areas.count)
					{
						area_definition *area = TAG_BLOCK_GET_ELEMENT(&zone->areas, area_ref->area_index, area_definition);
						real distance = ai_distance3d(&area->mean_point, &object_position);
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
			}
		}
		else
		{
			struct squad_definition *squad_definition = squad_definition_get(squad_index);
			if (squad_definition->initial_zone_index >= 0 && squad_definition->initial_zone_index < scenario->ai_zones.count)
			{
				zone_definition *zone = zone_definition_get(squad_definition->initial_zone_index);
				for (short area_index = 0; area_index < zone->areas.count && squad->num_dynamic_areas < MAXIMUM_DYNAMIC_AREAS_PER_SQUAD; area_index++)
				{
					area_definition *area = TAG_BLOCK_GET_ELEMENT(&zone->areas, area_index, area_definition);
					real distance = ai_distance3d(&area->mean_point, &object_position);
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

				if (!fp_ref_equals(current_position_index, FP_REF_NONE) && FIRING_POSITION_REF_STATIC(current_position_index))
				{
					firing_position_definition *current_position = firing_position_ref_get_definition(current_position_index);
					if (current_position != NULL)
					{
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
					else
					{
						in_dynamic_area = false;
					}
				}

				if (!in_dynamic_area)
				{
					actor_set_current_firing_position(iterator.index, FP_REF_NONE);
					actor->state.arrived = false;
				}
			}
		}
	}

	squad->last_dynamic_area_update_time = game_time_get();
}

real squad_adoption_distance_to_actor(long squad_index, long actor_index, short type)
{
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	real min_distance = k_real_max;

	if (squad_get_runtime_structure_bsp_reference_index(squad_index) == global_structure_bsp_index &&
		!game_team_is_enemy(actor->meta.team_index, SQUAD_GET(squad_index)->team_index))
	{
		squad_area_iterator iterator;
		squad_area_iterator_new(&iterator, (short)squad_index, 0xf, type);
		while (squad_area_iterator_next(&iterator) != NONE)
		{
			struct zone_definition *zone_definition = zone_definition_get(iterator.zone_index);
			area_definition *area = TAG_BLOCK_GET_ELEMENT(&zone_definition->areas, iterator.area_index, area_definition);
			real distance = ai_distance3d(&area->mean_point, &actor->input.position.body_position) - area->std_dev;
			distance = (distance > 0.0f) ? distance : 0.0f;
			if (distance < min_distance)
			{
				min_distance = distance;
			}
		}
	}

	return min_distance;
}

long squad_actor_adopt_squad(long actor_index, short type)
{
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	real best_distance = k_maximum_squad_adoption_distance;
	long result = NONE;

	squad_iterator iterator;
	squad_iterator_new(&iterator);
	squad_datum *squad;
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
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);

	if (actor->meta.squad_limbo)
	{
		if (actor->meta.squad_adoption_timeout > 0)
		{
			actor->meta.squad_adoption_timeout--;
		}

		if (actor->meta.squad_adoption_timeout == 0)
		{
			long squad_index = squad_actor_adopt_squad(actor_index, (short)(actor->input.root_vehicle_index != NONE));
			if (squad_index != NONE)
			{
				if (squad_index != actor->meta.squad_index)
				{
					actor_change_squad(actor_index, (short)squad_index);
				}
				actor->meta.squad_limbo = false;
				if (actor->firing_positions.dynamic_firing_set_support_object_index != NONE)
				{
					actor_dynamic_firing_set_support_object(actor_index, NONE);
				}
			}
			else
			{
				actor->meta.squad_adoption_timeout = (short)game_seconds_integer_to_ticks(3);
			}
		}
	}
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
		iterator->index = DATUM_INDEX_TO_ABSOLUTE_INDEX(iterator->iterator.get_index());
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
	if (ai_globals->ai_initialized_for_map && iterator->next_index != NONE)
	{
		actor = DATUM_GET(actor_data, iterator->next_index, actor_datum);
		iterator->index = iterator->next_index;
		iterator->next_index = actor->meta.next_actor_index;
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
		iterator->zone_index = match_assert_return(THIS_FILE, 4746, squad_definition)->initial_zone_index;
		if (squad_definition->initial_zone_index == NONE)
		{
			iterator->next_area_index = NONE;
		}
		else
		{
			struct zone_definition *zone_definition = zone_definition_get(iterator->zone_index);
			if (match_assert_return(THIS_FILE, 4756, zone_definition)->areas.count > 0)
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

					if (iterator->all_areas || TEST_FLAG(match_assert_return(THIS_FILE, 4815, area)->flags, _area_flags_vehicle_bit) == iterator->vehicle_areas)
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
								error(_error_category_ai, _error_silent, "AI ERROR: Area reference in order %s is invalid", iterator->orders->name);
							}
						}
						else
						{
							error(_error_category_ai, _error_silent, "AI ERROR: Zone reference in order %s is invalid", iterator->orders->name);
						}
					}
				}
			}
		}
		else
		{
			match_assert(THIS_FILE, 4874, iterator->zone_index == squad_definition_get(iterator->squad_index)->initial_zone_index);
			match_assert(THIS_FILE, 4875, iterator->zone_index != NONE);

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
			match_assert(THIS_FILE, 4932, prev);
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
			match_assert(THIS_FILE, 4959, prev);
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
	if (ai_globals->ai_initialized_for_map)
	{
		squad_datum *squad = SQUAD_GET(squad_index);
		SET_FLAG(squad->flags, _squad_runtime_blind_bit, blind);
	}
}

void squad_set_deaf(long squad_index, bool deaf)
{
	if (ai_globals->ai_initialized_for_map)
	{
		squad_datum *squad = SQUAD_GET(squad_index);
		SET_FLAG(squad->flags, _squad_runtime_deaf_bit, deaf);
	}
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
#endif
