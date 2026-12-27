#ifndef __SQUADS_H__
#define __SQUADS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/behavior.h"
#include "ai/zone.h"
#include "math/real_math_types.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	_actor_starting_location_required_bit = 0,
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

/* squad_definition.flags */
enum
{
	_squad_unused_bit = 0,
	_squad_never_search_bit,
	_squad_timer_starts_immediately_bit,
	_squad_delay_forever_bit,
	_squad_magic_sight_after_timer_bit,
	_squad_automatic_migration_bit,
	_squad_deprecated_bit,
	_squad_respawn_enabled_bit,
	_squad_blind_bit,
	_squad_deaf_bit,
	_squad_braindead_bit,
	_squad_3d_firing_positions_bit,
	_squad_initially_placed_bit,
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

enum
{
	_squad_unique_leader_normal = 0,
	_squad_unique_leader_none,
	_squad_unique_leader_random,
	_squad_unique_leader_sergeant_johnson,
	_squad_unique_leader_sergeant_lehto,
	NUMBER_OF_SQUAD_UNIQUE_LEADER_TYPES
};

enum
{
	MAXIMUM_DYNAMIC_AREAS_PER_SQUAD = 10
};

/* ---------- forward declarations */

struct actor_datum;
struct orders_definition;
struct scenario;
struct structure_bsp;

/* ---------- types */

struct actor_starting_location_definition
{
	c_old_string_id name;
	real_point3d position;
	real facing;
	short cluster_index;
	short pad32;
	unsigned long unused34;
	short character_palette_index;
	short weapon_palette_index;
	short vehicle_type_index;
	short seat_preference;
	unsigned long unused40[2];
	short grenade_type;
	short pad4A;
};

struct squad_definition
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
	unsigned long unused64[3];
	tag_block starting_locations;                 /* actor_starting_location_definition */
	unsigned long unused7C[3];
};

struct squad_group_definition
{
	char name[32];
	unsigned long unused20[12];
	short parent_index;
	short initial_orders_index;
	unsigned long unused54[12];
};

struct squad_datum
{
	short identifier;
	real major_upgrade_error;
	bool disable_dormant;
	short original_count;
	short current_count;
	short current_swarm_count;
	real current_strength_fraction;
	short prebattle_living_count;
	short current_in_combat_count;
	short current_fighting_count;
	real_point3d mean_position;
	bool blind;
	bool deaf;
	bool enemy_visible;
	long enemy_visible_timer;
	bool enemy_alive;
	long enemy_alive_timer;
	long corpse_ignore_time;
	bool enemy_traitor;
	bool enemy_target;
	bool post_combat;
	bool post_combat_delay;
	short post_combat_delay_timer;
	short enemies_defeated;
	bool stand_down;
	short remain_active_timer;
	bool playfighting;
	short orders_index;
	bool orders_locked;
	long orders_start_time;
	short num_dynamic_areas;
	zone_area_ref current_areas[MAXIMUM_DYNAMIC_AREAS_PER_SQUAD];
	short last_dynamic_area_update_time;
	long first_actor_index;
	long parent_index;
	long next_sibling_index;
	long first_vehicle_index;
	short team_index;
	bool active;
	long last_active_time;
	bool status_dirty;
	bool force_active;
	short runtime_structure_bsp_reference_index;
	unsigned long activation_cluster_bit_vector[BIT_VECTOR_SIZE_IN_LONGS(512)];
	long follow_target_unit_index;
	unsigned long style_bitvector[BIT_VECTOR_SIZE_IN_LONGS(k_behavior_names_count)];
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
	bool active;
	short current_count;
	short original_count;
	bool enemy_visible;
	short prebattle_living_count;
	short current_in_combat_count;
	real current_strength_fraction;
};

struct squad_iterator
{
	c_data_iterator<squad_datum> iterator;
	long index;
	long unknown_18;
};

struct squad_actor_iterator
{
	long unknown0;
	long squad_index;
	long index;
	long next_index;
};

struct squad_group_iterator
{
	c_data_iterator<squad_group_datum> iterator;
	long index;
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
	bool search_areas;
	orders_definition *orders;
};

/* ---------- prototypes */

void squads_initialize(void);
void squads_dispose(void);
void squads_initialize_for_new_map(void);
void squads_dispose_from_old_map(void);
void squads_create_for_new_map(void);
void squads_build_hierarchy(void);
void squads_update(void);
void squads_update_dirty_status(void);
void squads_unit_died(long unit_index);

void squad_create(long squad_index);
void squad_remove_vehicle(long squad_index, long vehicle_index);
void squad_load_in_squad(long child_squad_index, long parent_squad_index);
void squad_update_activation_cluster_bit_vector(long squad_index, bool update_actor_dormancy, long bit_vector_size, unsigned long const *active_area);
void squad_update_status(long squad_index);
void squad_stand_down(long squad_index);
void squad_control_actors(long squad_index);
void squad_timer_expire(long squad_index);
bool squad_consider_major_upgrade(short squad_index, real upgrade_chance);
bool squad_force_activate(long squad_index);
void squad_force_deactivate(long squad_index);
void squad_attach_actor(long actor_index, short squad_index, bool has_previous_team);
void squad_detach_actor(long actor_index, bool died);
void squadless_attach_actor(long actor_index);
void squadless_detach_actor(long actor_index);
void squad_set_blind(long squad_index, bool blind);
void squad_set_deaf(long squad_index, bool deaf);

void squad_change_orders(long squad_index, short order_index, bool locked);
void hierarchical_set_orders(long squad_group_index, short order_index);
bool squad_valid_orders(squad_datum *squad);
bool squad_group_valid_orders(squad_group_datum *squad_group);
orders_definition *squad_group_get_orders(squad_group_datum *squad_group);
orders_definition *squad_get_orders(squad_datum *squad);
void squad_debug_print_orders(long squad_index, short new_order_index);
void squad_group_debug_print_orders(long squad_group_index, short new_order_index);

short squad_get_runtime_structure_bsp_reference_index(long squad_index);
bool squad_runtime_within_structure_bsp(long squad_index, structure_bsp *structure_bsp);
void squad_set_runtime_structure_bsp_reference_index(long squad_index, short bsp_index);
bool squad_starting_within_structure_bsp(long squad_index, structure_bsp *structure_bsp);

void squad_iterator_new(squad_iterator *iterator);
squad_datum *squad_iterator_next(squad_iterator *iterator);
void squad_actor_iterator_new(squad_actor_iterator *iterator, long squad_index);
actor_datum *squad_actor_iterator_next(squad_actor_iterator *iterator);
void squad_group_iterator_new(squad_group_iterator *iterator);
squad_group_datum *squad_group_iterator_next(squad_group_iterator *iterator);
void squad_group_squad_iterator_new(squad_group_squad_iterator *iterator, long squad_group_index);
squad_datum *squad_group_squad_iterator_next(squad_group_squad_iterator *iterator);
void squad_area_iterator_new(squad_area_iterator *iterator, short squad_index, bool search_areas);
short squad_area_iterator_next(squad_area_iterator *iterator);

long squad_get_by_name(char const *squad_name);
long squad_get_by_name(scenario *scenario, char const *squad_name);
long squad_group_get_by_name(char const *squad_group_name);
long squad_group_get_by_name(scenario *scenario, char const *squad_group_name);

/* ---------- globals */

extern s_data_array *squad_data;
extern s_data_array *squad_group_data;
#ifdef TAG_BUILD
extern tag_block_definition actor_starting_locations_block;
extern tag_block_definition squad_groups_block;
extern tag_block_definition squads_block;
#endif

extern unsigned long style_all[BIT_VECTOR_SIZE_IN_LONGS(k_behavior_names_count)];

#endif // __SQUADS_H__
