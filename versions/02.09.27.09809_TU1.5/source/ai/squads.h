#ifndef __SQUADS_H__
#define __SQUADS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai_reference_frame.h"
#include "ai/behavior.h"
#include "ai/zone.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	_actor_starting_location_initially_asleep_bit = 0,
	_actor_infection_form_explode_bit,
	_actor_swarm_lock_on_position_bit,
	_actor_starting_location_always_place_bit,
	_actor_starting_location_initially_hidden_bit,
	k_actor_starting_location_flags_count
};

enum
{
	_ai_placement_seat_preference_default_bit = 0,
	_ai_placement_seat_preference_passenger_bit,
	_ai_placement_seat_preference_gunner_bit,
	_ai_placement_seat_preference_driver_bit,
	_ai_placement_seat_preference_small_cargo_bit,
	_ai_placement_seat_preference_large_cargo_bit,
	_ai_placement_seat_preference_no_driver_bit,
	_ai_placement_seat_preference_no_vehicle_bit,
	k_ai_placement_seat_preference_count
};

enum
{
	_actor_starting_movement_default = 0,
	_actor_starting_movement_climb,
	_actor_starting_movement_flying,
	k_actor_starting_movement_modes
};

/* squad_definition.flags */
enum
{
	_squad_unused_bit = 0,
	_squad_never_search_bit,
	_squad_timer_starts_immediately_bit,
	_squad_delay_forever_bit,
	_squad_magic_sight_after_timer_bit,
	_squad_automatic_migration_bit,
	_squad_blind_bit = 8,
	_squad_deaf_bit,
	_squad_braindead_bit,
	_squad_3d_firing_positions_bit,
	_squad_initially_placed_bit,
	_squad_units_not_enterable_by_player_bit,
	NUMBER_OF_SQUAD_FLAGS
};

enum
{
	_squad_major_upgrade_normal = 0,
	_squad_major_upgrade_few,
	_squad_major_upgrade_many,
	_squad_major_upgrade_none,
	_squad_major_upgrade_all,
	NUMBER_OF_SQUAD_MAJOR_UPGRADE_TYPES
};

/* squad_datum.flags */
enum e_squad_runtime_flags
{
	_squad_runtime_blind_bit = 0,
	_squad_runtime_deaf_bit,
	_squad_runtime_placed_bit,
	_squad_runtime_sighted_player_bit,
	_squad_runtime_sighted_enemy_bit,
	_squad_runtime_enemy_visible_bit,
	_squad_runtime_orders_locked_bit,
	_squad_runtime_active_bit,
	_squad_runtime_status_dirty_bit,
	_squad_runtime_force_active_bit,
	k_squad_runtime_flags_count
};

enum
{
	_squad_area_infantry = 0,
	_squad_area_vehicle,
	_squad_area_any
};

enum
{
	MAXIMUM_DYNAMIC_AREAS_PER_SQUAD = 10
};

/* ---------- macros */

#ifndef DEBUG
#define squad_debug_print_orders(squad_index, new_order_index) ((void)0)
#define squad_group_debug_print_orders(squad_group_index, new_order_index) ((void)0)
#endif

/* ---------- forward declarations */

struct actor_datum;
struct orders_definition;
struct scenario;

/* ---------- types */

struct actor_starting_location_definition
{
	c_old_string_id name;
	ai_point3d position;
	real_euler_angles2d facing_angles;
	unsigned long flags;
	short character_palette_index;
	short weapon_palette_index;
	short secondary_weapon_palette_index;
	byte pad26[0x2];
	short vehicle_type_index;
	short seat_preference;
	short grenade_type;
	short swarm_count;
	string_id variant_name;
	string_id vehicle_variant_name;
	real initial_movement_distance;
	short emitter_index;
	short initial_movement_mode;
	char placement_script_name[32];
	short placement_script_index;
};

struct squad_definition
{
	char name[32];
	unsigned long flags;
	short team_index;
	short parent_index;
	real squad_delay_timer;
	short normal_diff_count;
	short insane_diff_count;
	short major_upgrade;
	byte pad32[0x2];
	short vehicle_type_index;
	short character_palette_index;
	short initial_zone_index;
	byte pad3a[0x2];
	short weapon_palette_index;
	short secondary_weapon_palette_index;
	short grenade_type;
	short initial_orders_index;
	string_id vehicle_variant_name;
	tag_block starting_locations;
	char placement_script_name[32];
	short placement_script_index;
};

struct squad_group_definition
{
	char name[32];
	short parent_index;
	short initial_orders_index;
};

struct squad_datum
{
	short identifier;
	short flags;
	real major_upgrade_error;
	short original_count;
	short current_count;
	short current_swarm_count;
	real current_strength_fraction;
	short prebattle_living_count;
	short current_in_combat_count;
	real_point3d mean_position;
	short spawn_count;
	char highest_combat_status;
	short remain_active_timer;
	short orders_index;
	long orders_start_time;
	char num_dynamic_areas;
	zone_area_ref current_areas[MAXIMUM_DYNAMIC_AREAS_PER_SQUAD];
	long last_dynamic_area_update_time;
	bool orders_in_secondary;
	short next_order_index;
	short next_order_timer;
	short next_order_dialogue_type;
	long first_actor_index;
	long parent_index;
	long first_vehicle_index;
	short next_sibling_index;
	char team_index;
	long last_active_time;
	short ticks_outside_of_pvs;
	short runtime_structure_bsp_reference_index;
	long follow_target_unit_index;
	c_static_flags<k_behavior_names_count> style_bitvector;
};

struct squad_group_datum
{
	short identifier;
	long first_group_child_index;
	long first_leaf_child_index;
	long next_sibling_index;
	long parent_index;
	short orders_index;
	bool orders_locked;
	long orders_start_time;
	short next_order_index;
	short next_order_timer;
	short next_order_dialogue_type;
	bool active;
	bool placed;
	short current_count;
	short original_count;
	bool enemy_visible;
	short prebattle_living_count;
	short current_in_combat_count;
	real current_strength_fraction;
	short highest_combat_status;
};

struct squad_iterator
{
	c_data_iterator<squad_datum> iterator;
	long index;
};

struct squad_actor_iterator
{
	long squad_index;
	long index;
	long next_index;
};

struct squad_group_squad_iterator
{
	squad_group_datum *cur_group;
	squad_group_datum *root_group;
	long squad_index;
	long next_squad_index;
	long last_squad_index;
};

struct squad_area_iterator
{
	short squad_index;
	short area_index;
	short next_area_index;
	short zone_index;
	short area_type_flags;
	bool vehicle_areas;
	byte unknownB;
	bool all_areas;
	orders_definition *orders;
};

/* ---------- prototypes */

#ifdef OPENH2_NATIVE
/* port: check authored AI data during scenario loading. */
bool squad_definitions_valid(scenario const *scenario);
#endif

void squad_create(long squad_index, short scripted_starting_location_index, short count, bool callback, bool run_garbage_collection);
void squad_area_iterator_new(squad_area_iterator *iterator, short squad_index, short area_type_flags, short area_type);
short squad_area_iterator_next(squad_area_iterator *iterator);
orders_definition *squad_get_orders(squad_datum *squad);
bool squad_valid_orders(squad_datum *squad);
void starting_location_new(actor_starting_location_definition *starting_location);
void squadless_attach_actor(long actor_index);
void squadless_detach_actor(long actor_index);
void squad_attach_actor(long actor_index, short squad_index, bool has_previous_team);
void squad_detach_actor(long actor_index, bool died);
void squad_update_status(long squad_index);
void major_upgrade_chance(long character_definition_index, short upgrade_type, bool *force_major, bool *is_random, real *random_chance);
bool squad_consider_major_upgrade(short squad_index, real upgrade_chance);
void actor_update_squad_status(long actor_index);
void squads_initialize(void);
void squads_dispose(void);
void squads_initialize_for_new_map(void);
void squads_dispose_from_old_map(void);
void squads_create_for_new_map(void);
void squads_update(void);
void squads_handle_deleted_unit(long deleted_object_index);
void squad_iterator_new(squad_iterator *iterator);
squad_datum *squad_iterator_next(squad_iterator *iterator);
void squad_actor_iterator_new(squad_actor_iterator *iterator, long squad_index);
actor_datum *squad_actor_iterator_next(squad_actor_iterator *iterator);
bool squad_runtime_within_structure_bsp(long squad_index);
short squad_get_runtime_structure_bsp_reference_index(long squad_index);
void squad_set_runtime_structure_bsp_reference_index(long squad_index, short bsp_index);
void squad_force_deactivate(long squad_index);
void squad_remove_vehicle(long squad_index, long vehicle_index);
bool squad_verify_script_references(long squad_index, bool suppress_errors);
bool squad_arrived(long squad_index);
bool squad_in_vehicles(long squad_index);
void squad_group_squad_iterator_new(squad_group_squad_iterator *iterator, long squad_group_index);
squad_datum *squad_group_squad_iterator_next(squad_group_squad_iterator *iterator);
bool squad_ancestor_of_squad_group(long squad_index, long squad_group_index);
void squad_set_deaf(long squad_index, bool deaf);
void squad_set_blind(long squad_index, bool blind);
void squad_vehicle_change_squad(long vehicle_index, long squad_index);
void ai_handle_squad_placement(long squad_index);
void squads_update_dirty_status(void);
void squad_load_in_squad(long child_squad_index, long parent_squad_index);
void squad_change_orders(long squad_index, short order_index, bool locked);
void hierarchical_set_orders(long squad_group_index, short order_index);
real squad_adoption_distance_to_actor(long squad_index, long actor_index, short type);
long squad_get_by_name(char const *squad_name);
long squad_get_by_name(scenario *scenario, char const *squad_name);
long squad_group_get_by_name(char const *squad_group_name);
long squad_group_get_by_name(scenario *scenario, char const *squad_group_name);

#ifdef DEBUG
void squad_debug_print_orders(long squad_index, short new_order_index);
void squad_group_debug_print_orders(long squad_group_index, short new_order_index);
#endif

/* ---------- globals */

extern s_data_array *squad_data;
extern s_data_array *squad_group_data;
extern c_static_flags<k_behavior_names_count> style_all;

#endif // __SQUADS_H__
