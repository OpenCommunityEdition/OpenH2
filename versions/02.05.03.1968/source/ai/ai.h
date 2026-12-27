#ifndef __AI_H__
#define __AI_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/event_handling.h"
#include "scenario/scenario.h"

/* ---------- constants */

/* ai_handle_unit_effect */
enum
{
	_ai_unit_effect_bump = 0,
	_ai_unit_effect_shooting = 2
};

/* ai_handle_spatial_effect */
enum
{
	_ai_spatial_effect_environmental_noise = 0,
	_ai_spatial_effect_weapon_impact = 3,
	_ai_spatial_effect_weapon_detonation
};

enum e_ai_sound_volume
{
	_ai_sound_volume_silent = 0,
	_ai_sound_volume_medium,
	_ai_sound_volume_loud,
	_ai_sound_volume_shout,
	_ai_sound_volume_quiet,
	NUMBER_OF_AI_SOUND_VOLUMES
};

/* results of ai_test_line_of_sight */
enum
{
	_ai_line_of_sight_clear = 0,
	_ai_line_of_sight_occluded,
	_ai_line_of_sight_from_cover,
	_ai_line_of_sight_to_cover,
	_ai_line_of_sight_obstructed,
	NUMBER_OF_AI_LINE_OF_SIGHTS
};

/* modes of ai_test_line_of_sight */
enum
{
	_ai_line_of_sight_normal = 0,
	_ai_line_of_sight_expand_source,
	_ai_line_of_sight_expand_target,
	NUMBER_OF_AI_LINE_OF_SIGHT_MODES
};

enum
{
	MAXIMUM_RECENT_CONVERSATIONS = 16,
	NUMBER_OF_CACHED_SPATIAL_EFFECTS = 32,
	MAXIMUM_ENTERABLE_VEHICLES = 32,
	MAXIMUM_NUMBER_OF_MOUNTED_WEAPON_UNITS = 8
};

/* ---------- macros */

#define NEXT_SPATIAL_EFFECT_INDEX(index) (((index) + 1) & (NUMBER_OF_CACHED_SPATIAL_EFFECTS - 1))

/* ---------- forward declarations */

struct damage_data;
union real_point3d;

/* ---------- types */

struct recent_conversation
{
	short definition_index;
	bool unable_to_begin;
	bool finished_successfully;
	long finish_time;
	unsigned long unused[2];
};

struct ai_vehicle_enterable
{
	long vehicle_index;
	real radius;
	short team_bitmask;
	short actor_type_bitmask;
	short ai_indices_count;
	long ai_indices[6];
};

struct ai_globals_type
{
	bool ai_active;
	bool ai_initialized_for_map;
	bool ai_has_control_data;
	bool time_given_this_frame;
	bool selected_firing_position_this_tick;
	bool built_path_this_tick;
	short last_highest_service_timer;
	short current_highest_service_timer;
	long first_squadless_actor_index;
	long highest_clump_refresh_weight;
	real major_upgrade_error;
	bool dialogue_triggers_enabled;
	long last_chatter_time[2];
	long last_talk_time[2];
	long last_shout_time[2];
	short recent_conversation_count;
	short recent_conversation_next_index;
	recent_conversation recent_conversations[MAXIMUM_RECENT_CONVERSATIONS];
	short spatial_effects_first_index;
	short spatial_effects_last_index;
	ai_sound_data spatial_effects[NUMBER_OF_CACHED_SPATIAL_EFFECTS];
	bool grenades_enabled;
	short enterable_vehicle_count;
	ai_vehicle_enterable enterable_vehicles[MAXIMUM_ENTERABLE_VEHICLES];
	short mounted_weapon_unit_count;
	long mounted_weapon_unit_indices[MAXIMUM_NUMBER_OF_MOUNTED_WEAPON_UNITS];
	long last_squad_placed;
};

/* ---------- prototypes */

void ai_initialize(void);
void ai_dispose(void);
void ai_initialize_for_new_map(void);
void ai_dispose_from_old_map(void);
void ai_initialize_for_new_structure_bsp(void);
void ai_dispose_from_old_structure_bsp(void);
void ai_place(long game_mode);
void ai_update(void);
bool ai_globals_get_ai_active(void);
void ai_globals_set_ai_active(bool enable);
void ai_globals_dialogue_triggers_enabled(bool enable);
void ai_globals_grenades_enabled(bool enable);
void ai_get_major_upgrade_chance(short upgrade_type, bool *force_major, bool *is_random, real *random_chance);
bool ai_adjust_damage(long owner_actor_index, damage_data *damage_data, real *damage);
void ai_erase(long squad_index, bool immediate);
bool ai_release_inactive_swarms(char *result_description, bool *more_to_release, unsigned char *working_memory, short working_memory_size);
void ai_find_inactive_encounters(unsigned char *working_memory, short working_memory_size);
bool ai_release_inactive_encounters(char *result_description, bool *more_to_release, unsigned char *working_memory, short working_memory_size);
bool ai_test_line_of_fire(long actor_index, long ignore_unit_index, real_point3d const *origin, real_vector3d const *vector, long *prop_index_reference);
short ai_test_line_of_sight(real_point3d const *p0, short p0_cluster_index, real_point3d const *p1, short p1_cluster_index, short mode, bool ignore_breakable_surfaces, long ignore_object_index, bool ignore_vehicles, bool allow_early_out);
bool ai_test_ballistic_line_of_fire(long actor_index, real_point3d const *origin, real arc_time, real_vector3d const *arc_initial_velocity, real arc_acceleration, long ignore_object_index, bool ignore_vehicles);
bool ai_try_vehicle_eviction(long actor_index, long requesting_unit_index, bool actually_evict);
long ai_get_responsible_unit(long object_index, bool responsible_for_weapon_fire);
void ai_handle_death(long unit_index, long owner_object_index, short damage_category);
bool ai_handle_killing_spree(long unit_index, short killing_spree_count);
void ai_handle_allegiance_status_changed(short team1_index, short team2_index, bool broken, bool permanently_broken);
void ai_handle_allegiance_broken_notification(short team1_index, short team2_index, bool broken);
void ai_update_team_status(void);
void ai_handle_bump(long biped_index, long object_index, real_vector3d const *old_velocity);
void ai_handle_damage(long unit_index, long shooter_object_index, short damage_category, real fraction, real_vector3d *damage_velocity, bool delayed);
void ai_handle_stun(long unit_index, real stun, real_vector3d *damage_velocity);
void ai_create_mounted_weapons_for_unit(long unit_index);
void ai_handle_deleted_object(long deleted_object_index);
void ai_reset(void);
void ai_handle_squad_editing(void);
void ai_handle_squad_addition(long squad_index);
void ai_handle_squad_deletion(unsigned long const *deleted_squads_bit_vector);
void ai_handle_squad_group_addition(long squad_group_index);
void ai_handle_squad_group_deletion(unsigned long const *deleted_squad_groups_bitvector);
void ai_handle_orders_addition(long unused, long order_index);
void ai_handle_orders_deletion(long unused, unsigned long const *deleted_orders_bit_vector);
void ai_handle_zone_addition(long new_zone_index);
void ai_handle_zone_deletion(unsigned long const *deleted_zones_bit_vector);
bool ai_handle_script_verification(void);
void ai_handle_firing_position_move(short zone_index, short firing_position_index);
void ai_handle_cs_data_point_move(short point_set_index, short point_index);
void ai_handle_unit_effect(long owner_unit_index, short effect_type, short volume);
void ai_handle_enter_vehicle(long unit_index, long vehicle_index);
void ai_handle_exit_vehicle(long unit_index, long vehicle_index);
bool ai_enemies_can_see_player(void);
bool ai_enemies_attacking_player(void);
void ai_handle_spatial_effect(long object_index, real_point3d const *position, short effect_type, short volume, short count);
short ai_get_race_from_team_index(short team_index);

/* ---------- globals */

extern ai_globals_type *ai_globals;

#endif // __AI_H__
