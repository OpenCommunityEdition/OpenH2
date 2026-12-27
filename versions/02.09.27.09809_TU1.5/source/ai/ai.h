#ifndef __AI_H__
#define __AI_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/event_handling.h"
#include "scenario/scenario.h"

/* ---------- constants */

enum e_ai_sound_volume
{
	_ai_sound_volume_silent = 0,
	_ai_sound_volume_medium,
	_ai_sound_volume_loud,
	_ai_sound_volume_shout,
	_ai_sound_volume_quiet,
	k_ai_sound_volumes_count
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
	_danger_none = 0,
	_danger_broadly_facing,
	_danger_shooting_near,
	_danger_shooting_at,
	_danger_extremely_close,
	_danger_shield_damage,
	_danger_shield_extended_damage,
	_danger_body_damage,
	_danger_body_extended_damage,
	k_danger_level_count
};

enum
{
	NUMBER_OF_CACHED_SPATIAL_EFFECTS = 32,
	MAXIMUM_NUMBER_OF_MOUNTED_WEAPON_UNITS = 8
};

/* ---------- macros */

#define NEXT_SPATIAL_EFFECT_INDEX(index) (((index) + 1) & (NUMBER_OF_CACHED_SPATIAL_EFFECTS - 1))

/* ---------- forward declarations */

struct ai_player_state;
struct ai_point3d;
struct real_matrix4x3;
struct s_damage_data;

/* ---------- types */

struct ai_globals_type
{
	bool ai_active;
	bool ai_initialized_for_map;
	bool ai_has_control_data;
	bool selected_firing_position_this_tick;
	bool built_path_this_tick;
	short last_highest_pathfinding_service_timer;
	short current_highest_pathfinding_service_timer;
	bool pathfinding_time_given_this_frame;
	short last_highest_perception_service_timer;
	short current_highest_perception_service_timer;
	bool perception_time_given_this_frame;
	long first_squadless_actor_index;
	long highest_clump_refresh_weight;
	real major_upgrade_error;
	bool dialogue_enabled;
	short dialogue_suppression_ticks;
	long last_chatter_time[2];
	long last_talk_time[2];
	long last_shout_time[2];
	short spatial_effects_first_index;
	short spatial_effects_last_index;
	ai_sound_data spatial_effects[NUMBER_OF_CACHED_SPATIAL_EFFECTS];
	bool grenades_enabled;
	short mounted_weapon_unit_count;
	long mounted_weapon_unit_indices[MAXIMUM_NUMBER_OF_MOUNTED_WEAPON_UNITS];
	long last_squad_placed;
	short perception_refresh_last_index;
	short active_ai_count;
	long last_player_shooting_time;
	long last_prop_track_cleanup_time;
};

/* ---------- prototypes */

void ai_initialize(void);
void ai_dispose(void);
void ai_initialize_for_new_map(void);
void ai_dispose_from_old_map(void);
void ai_initialize_for_new_structure_bsp(void);
void ai_dispose_from_old_structure_bsp(void);
void ai_initialize_for_saved_game(long game_state_proc_flags);
void ai_players_reset(void);
void ai_player_state_create(long player_index);
void ai_player_state_delete(long player_index);
short ai_player_index_get(long player_index);
ai_player_state *ai_player_state_get(long player_index);
void ai_place(long game_mode);
void ai_update(void);
bool ai_globals_get_ai_active(void);
void ai_globals_set_ai_active(bool enable);
void ai_globals_grenades_enabled(bool enable);
void ai_globals_dialogue_enable(bool enable);
bool ai_globals_dialogue_enabled(void);
void ai_globals_dialogue_suppress(real time);
bool ai_adjust_damage(long owner_actor_index, s_damage_data *damage_data, real *damage);
void ai_erase(long squad_index, bool immediate);
long ai_release_inactive_swarms(long garbage_collection_mode, byte *working_memory, long working_memory_size, bool *more_to_release, char *description, long description_length);
void ai_find_inactive_squads(long garbage_collection_mode, byte *working_memory, long working_memory_size);
long ai_release_inactive_squads(long garbage_collection_mode, byte *working_memory, long working_memory_size, bool *more_to_release, char *description, long description_length);
bool ai_find_location(real_point3d const *position, struct location *location);
bool ai_test_line_of_fire(long actor_index, long ignore_unit_index, real_point3d const *origin, real_vector3d const *vector, long *prop_index_reference);
short ai_test_line_of_sight(real_point3d const *p0, short p0_cluster_index, real_point3d const *p1, short p1_cluster_index, short mode, bool ignore_breakable_surfaces, long ignore_object_index, bool ignore_vehicles, bool allow_early_out, long *blocking_object_index_reference);
bool ai_test_ballistic_line_of_fire(long actor_index, real_point3d const *origin, real arc_time, real_vector3d const *arc_initial_velocity, real arc_acceleration, long ignore_object_index, bool ignore_vehicles);
bool ai_try_vehicle_eviction(long actor_index, long requesting_unit_index, bool actually_evict);
long ai_get_unit_responsible_for_damage(long damage_owner_object_index, bool responsible_for_weapon_fire);
void ai_handle_death(long unit_index, long damage_owner_object_index, short damage_category, real damage_fraction);
bool ai_handle_killing_spree(long unit_index, short killing_spree_count);
void ai_handle_allegiance_status_changed(short team1_index, short team2_index, bool broken, bool permanently_broken);
void ai_update_team_status(void);
bool ai_get_active_clusters(unsigned long *activation_bitvector, short cluster_count);
void ai_handle_bump(long biped_index, long object_index, real_vector3d const *old_velocity);
void ai_handle_damage(long unit_index, long damage_owner_object_index, short damage_category, real fraction, real_vector3d const *damage_velocity, bool delayed);
void ai_handle_stun(long unit_index, real stun, real_vector3d const *damage_velocity);
void ai_handle_projectile_attach(long actor_index, long projectile_index);
real ai_danger_level(short danger_level);
real ai_chance_this_tick(real chance_per_second);
void ai_create_mounted_weapons_for_unit(long unit_index);
void ai_handle_deleted_object(long deleted_object_index);
void ai_reset(void);
void ai_handle_squad_addition(long squad_index);
void ai_handle_squad_deletion(unsigned long const *deleted_squads_bit_vector);
void ai_handle_squad_group_addition(long squad_group_index);
void ai_handle_squad_group_deletion(unsigned long const *deleted_squad_groups_bitvector);
void ai_handle_orders_addition(long unused, long order_index);
void ai_handle_orders_deletion(long unused, unsigned long const *deleted_orders_bit_vector);
void ai_handle_zone_addition(long new_zone_index);
void ai_handle_zone_deletion(unsigned long const *deleted_zones_bit_vector);
bool ai_handle_script_verification(bool suppress_errors);
void ai_handle_firing_position_move(short zone_index, short firing_position_index, real_vector3d const *surface_normal);
void ai_handle_well_point_move(short well_index, short point_index, real_vector3d const *surface_normal);
void ai_handle_ai_point_move(real_point3d *point_in, ai_point3d *ai_point_out);
void ai_handle_cs_data_point_move(short point_set_index, short point_index);
void ai_handle_unit_effect(long owner_unit_index, e_sound_type effect_type, e_ai_sound_volume volume);
void ai_handle_enter_vehicle(long unit_index, long vehicle_index);
void ai_handle_weapon_trade(long actor_index, long player_index, long old_weapon_index, long new_weapon_index);
void ai_handle_effect_creation(long character_definition_index, short ticks, long object_index, short node_index, real velocity_min, real velocity_max, real_matrix4x3 *local_transform);
bool ai_enemies_can_see_player(long *object_index);
bool ai_enemies_attacking_player(void);
void ai_handle_spatial_effect(long object_index, real_point3d const *position, short effect_type, short volume, short count);
void ai_handle_projectile_impact(long projectile_index, long hit_object_index);
void ai_verify_tags(void);
char *ai_describe_actor(long actor_index, long unit_index, bool include_squad, char *buffer, long bufsize);
long ai_get_root_vehicle(long vehicle_index);
void ai_get_center_of_mass(long object_index, real_point3d *center_of_mass);
void *ai_scratch_allocate(unsigned int size);
void ai_scratch_free(void *buffer);
void ai_handle_player_bsp_teleport(long player_index, short structure_bsp_index);

/* ---------- globals */

extern ai_globals_type *ai_globals;
extern ai_player_state *g_ai_players;

#endif // __AI_H__
