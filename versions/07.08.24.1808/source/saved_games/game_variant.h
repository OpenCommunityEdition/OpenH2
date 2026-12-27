#ifndef __GAME_VARIANT_H__
#define __GAME_VARIANT_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/static_arrays.h"

/* ---------- constants */

enum e_game_engine_type
{
	_game_engine_type_none = 0,
	_game_engine_type_ctf,
	_game_engine_type_slayer,
	_game_engine_type_oddball,
	_game_engine_type_king,
	_game_engine_type_race,
	_game_engine_type_headhunter,
	_game_engine_type_juggernaut,
	_game_engine_type_territories,
	_game_engine_type_assault,
	_game_engine_type_unused,
	k_number_of_game_engine_types,

	k_first_usable_game_engine_type = _game_engine_type_ctf,
	k_last_usable_game_engine_type = _game_engine_type_assault
};

enum e_game_variant_type
{
	_game_variant_type_slayer = 0,
	_game_variant_type_oddball,
	_game_variant_type_juggernaut,
	_game_variant_type_king,
	_game_variant_type_ctf,
	_game_variant_type_assault,
	_game_variant_type_territories,
	k_game_variant_type_count
};

enum e_built_in_game_variant
{
	_built_in_game_variant_slayer_duel = 0,
	_built_in_game_variant_rumble_slayer,
	_built_in_game_variant_team_slayer,
	_built_in_game_variant_rumble_rockets,
	_built_in_game_variant_team_rockets,
	_built_in_game_variant_rumble_shotguns,
	_built_in_game_variant_pistols,
	_built_in_game_variant_rifle_duel,
	_built_in_game_variant_brutes,
	_built_in_game_variant_sword_duel,
	_built_in_game_variant_snipers,
	_built_in_game_variant_elimination,
	_built_in_game_variant_multi_flag_ctf,
	_built_in_game_variant_classic_ctf,
	_built_in_game_variant_shotgun_ctf,
	_built_in_game_variant_1_flag_ctf,
	_built_in_game_variant_1_flag_ctf_fast,
	_built_in_game_variant_multi_bomb,
	_built_in_game_variant_assault,
	_built_in_game_variant_rapid_assault,
	_built_in_game_variant_major_assault,
	_built_in_game_variant_minor_assault,
	_built_in_game_variant_crazy_king,
	_built_in_game_variant_team_crazy_king,
	_built_in_game_variant_oddball,
	_built_in_game_variant_teamball,
	_built_in_game_variant_three_plots,
	_built_in_game_variant_land_grab,
	k_built_in_game_variant_count
};

enum e_game_variant_flags
{
	_game_variant_built_in_bit = 0,
	k_game_variant_flag_count
};

enum e_game_engine_flags
{
	_game_engine_teams_enabled_bit = 0,
	_game_engine_motion_sensor_bit,
	_game_engine_invisibility_bit,
	_game_engine_rounds_reset_map_bit,
	_game_engine_tie_resolution_bit,
	_game_engine_observers_bit,
	_game_engine_team_changing_bit,
	_game_engine_friendly_fire_bit,
	_game_engine_overshields_on_map_bit,
	_game_engine_active_camo_on_map_bit,
	_game_engine_grenades_on_map_bit,
	_game_engine_starting_grenades_bit,
	_game_engine_players_extra_damage_bit,
	_game_engine_players_damage_resistant_bit,
	_game_engine_force_even_teams_bit,
	k_game_engine_flag_count
};

enum e_slayer_variant_flags
{
	_slayer_variant_bonus_points_bit = 0,
	_slayer_variant_suicide_point_loss_bit,
	_slayer_variant_death_point_loss_bit,
	k_slayer_variant_flag_count
};

/* also the flags of assault */
enum e_ctf_variant_flags
{
	_ctf_variant_unused_bit = 0,
	_ctf_variant_sudden_death_bit,
	_ctf_variant_flag_may_be_returned_bit,
	_ctf_variant_flag_at_home_to_score_bit,
	_ctf_variant_driving_gunning_with_flag_bit,
	_ctf_variant_sticky_arming_bit,
	_ctf_variant_carrier_damage_resistant_bit,
	_ctf_variant_carrier_invisible_bit,
	k_ctf_variant_flag_count
};

enum e_oddball_variant_flags
{
	_oddball_variant_driving_gunning_with_ball_bit = 0,
	_oddball_variant_carrier_invisible_bit,
	_oddball_variant_carrier_damage_resistant_bit,
	k_oddball_variant_flag_count
};

enum e_king_variant_flags
{
	_king_variant_uncontested_hill_bit = 0,
	_king_variant_team_time_multiplier_bit,
	_king_variant_extra_damage_on_hill_bit,
	_king_variant_damage_resistant_on_hill_bit,
	_king_variant_invisible_on_hill_bit,
	k_king_variant_flag_count
};

enum e_juggernaut_variant_flags
{
	_juggernaut_variant_motion_sensor_bit = 0,
	_juggernaut_variant_overshields_bit,
	_juggernaut_variant_active_camo_bit,
	_juggernaut_variant_betrayal_point_loss_bit,
	_juggernaut_variant_extra_damage_bit,
	_juggernaut_variant_infinite_ammo_bit,
	_juggernaut_variant_damage_resistant_bit,
	k_juggernaut_variant_flag_count
};

enum e_game_variant_round_setting
{
	_game_variant_round_setting_1_round = 0,
	_game_variant_round_setting_2_rounds,
	_game_variant_round_setting_4_rounds,
	_game_variant_round_setting_6_rounds,
	_game_variant_round_setting_best_of_3,
	_game_variant_round_setting_best_of_5,
	_game_variant_round_setting_best_of_7,
	k_game_variant_round_setting_count
};

enum e_game_variant_shield_setting
{
	_game_variant_shield_setting_normal_shields = 0,
	_game_variant_shield_setting_no_shields,
	_game_variant_shield_setting_overshields,
	k_game_variant_shield_setting_count
};

enum e_game_variant_team_score_setting
{
	_game_variant_team_score_setting_sum = 0,
	_game_variant_team_score_setting_minimum,
	_game_variant_team_score_setting_maximum,
	k_game_variant_team_score_setting_count
};

enum e_game_variant_team_respawn_setting
{
	_game_variant_team_respawn_setting_inheritance = 0,
	_game_variant_team_respawn_setting_cycling,
	_game_variant_team_respawn_setting_none,
	k_game_variant_team_respawn_setting_count
};

/* of vehicles and weapons */
enum e_game_variant_respawn_setting
{
	_game_variant_respawn_setting_map_default = 0,
	_game_variant_respawn_setting_no_respawn,
	_game_variant_respawn_setting_half,
	_game_variant_respawn_setting_double,
	k_game_variant_respawn_setting_count
};

enum e_game_variant_light_land_vehicle
{
	_game_variant_light_land_vehicle_map_default = 0,
	_game_variant_light_land_vehicle_warthog,
	_game_variant_light_land_vehicle_gauss_warthog,
	_game_variant_light_land_vehicle_ghost,
	_game_variant_light_land_vehicle_unused4,
	_game_variant_light_land_vehicle_spectre,
	_game_variant_light_land_vehicle_random,
	_game_variant_light_land_vehicle_none,
	k_game_variant_light_land_vehicle_count
};

enum e_game_variant_heavy_land_vehicle
{
	_game_variant_heavy_land_vehicle_map_default = 0,
	_game_variant_heavy_land_vehicle_scorpion,
	_game_variant_heavy_land_vehicle_wraith,
	_game_variant_heavy_land_vehicle_random,
	_game_variant_heavy_land_vehicle_none,
	k_game_variant_heavy_land_vehicle_count
};

enum e_game_variant_flying_vehicle
{
	_game_variant_flying_vehicle_map_default = 0,
	_game_variant_flying_vehicle_on,
	_game_variant_flying_vehicle_unused2,
	_game_variant_flying_vehicle_random,
	_game_variant_flying_vehicle_none,
	k_game_variant_flying_vehicle_count
};

enum e_game_variant_turret_vehicle
{
	_game_variant_turret_vehicle_map_default = 0,
	_game_variant_turret_vehicle_machine_gun,
	_game_variant_turret_vehicle_unused2,
	_game_variant_turret_vehicle_unused3,
	_game_variant_turret_vehicle_needler_turret,
	_game_variant_turret_vehicle_random,
	_game_variant_turret_vehicle_none,
	k_game_variant_turret_vehicle_count
};

enum e_game_variant_weapon_set
{
	_game_variant_weapon_set_map_default = 0,
	_game_variant_weapon_set_none,
	_game_variant_weapon_set_rockets,
	_game_variant_weapon_set_shotguns,
	_game_variant_weapon_set_swords,
	_game_variant_weapon_set_brute_shots,
	_game_variant_weapon_set_halo_classic,
	_game_variant_weapon_set_new_classic,
	_game_variant_weapon_set_heavy_weapons,
	_game_variant_weapon_set_all_duals,
	_game_variant_weapon_set_no_duals,
	_game_variant_weapon_set_rifles,
	_game_variant_weapon_set_sniping,
	_game_variant_weapon_set_no_sniping,
	_game_variant_weapon_set_pistols,
	_game_variant_weapon_set_plasma,
	_game_variant_weapon_set_human,
	_game_variant_weapon_set_covenant,
	_game_variant_weapon_set_unused18,
	_game_variant_weapon_set_random_set,
	k_game_variant_weapon_set_count
};

enum e_game_variant_starting_weapon
{
	_game_variant_starting_weapon_map_default = 0,
	_game_variant_starting_weapon_none,
	_game_variant_starting_weapon_random,
	_game_variant_starting_weapon_battle_rifle,
	_game_variant_starting_weapon_magnum,
	_game_variant_starting_weapon_smg,
	_game_variant_starting_weapon_plasma_pistol,
	_game_variant_starting_weapon_plasma_rifle,
	_game_variant_starting_weapon_rocket_launcher,
	_game_variant_starting_weapon_shotgun,
	_game_variant_starting_weapon_sniper_rifle,
	_game_variant_starting_weapon_brute_shot,
	_game_variant_starting_weapon_needler,
	_game_variant_starting_weapon_carbine,
	_game_variant_starting_weapon_beam_rifle,
	_game_variant_starting_weapon_unused15,
	_game_variant_starting_weapon_unused16,
	_game_variant_starting_weapon_plasma_sword,
	_game_variant_starting_weapon_brute_plasma_rifle,
	_game_variant_starting_weapon_sentinel_beam,
	_game_variant_starting_weapon_unused20,
	k_game_variant_starting_weapon_count
};

/* flags in ctf, bombs in assault */
enum e_ctf_variant_game_type
{
	_ctf_variant_game_type_all_flags = 0,
	_ctf_variant_game_type_single_flag,
	_ctf_variant_game_type_neutral_flag,
	k_ctf_variant_game_type_count
};

/* s_ctf_variant.flag_hit_damage, s_oddball_variant.ball_hit_damage */
enum e_game_variant_hit_damage
{
	_game_variant_hit_damage_massive = 0,
	_game_variant_hit_damage_normal,
	k_game_variant_hit_damage_count
};

enum e_ctf_speed_with_flag
{
	_ctf_speed_with_flag_slow = 0,
	_ctf_speed_with_flag_normal,
	_ctf_speed_with_flag_fast,
	k_ctf_speed_with_flag_count
};

enum e_ctf_waypoint_to_own_flag
{
	_ctf_waypoint_to_own_flag_when_dropped = 0,
	_ctf_waypoint_to_own_flag_always,
	_ctf_waypoint_to_own_flag_when_away,
	_ctf_waypoint_to_own_flag_off,
	k_ctf_waypoint_to_own_flag_count
};

enum e_oddball_speed_with_ball
{
	_oddball_speed_with_ball_slow = 0,
	_oddball_speed_with_ball_normal,
	_oddball_speed_with_ball_fast,
	k_oddball_speed_with_ball_count
};

enum e_oddball_waypoint_to_ball
{
	_oddball_waypoint_to_ball_always = 0,
	_oddball_waypoint_to_ball_when_dropped,
	_oddball_waypoint_to_ball_team_control,
	_oddball_waypoint_to_ball_off,
	k_oddball_waypoint_to_ball_count
};

enum e_juggernaut_movement_speed
{
	_juggernaut_movement_speed_slow = 0,
	_juggernaut_movement_speed_normal,
	_juggernaut_movement_speed_fast,
	k_juggernaut_movement_speed_count
};

enum
{
	k_game_variant_name_length = 32
};

/* ---------- types */

enum e_controller_index;
enum e_saved_game_file_type;
struct s_saved_game_io_completion;

struct s_slayer_variant
{
	unsigned long flags;
};

/* also used by assault, whose bomb is the flag */
struct s_ctf_variant
{
	unsigned long flags;
	long flag_reset_time;
	long speed_with_flag;
	long flag_hit_damage;
	long waypoint_to_own_flag;
	long game_type;
	short bomb_arming_time;
	short bomb_fuse_time;
};

struct s_oddball_variant
{
	unsigned long flags;
	short ball_count;
	short ball_hit_damage;
	short speed_with_ball;
	short waypoint_to_ball;
};

struct s_king_variant
{
	unsigned long flags;
	short hill_move_time;
};

struct s_juggernaut_variant
{
	unsigned long flags;
	short juggernaut_movement_speed;
};

struct s_territories_variant
{
	short territory_count;
	short territory_contest_time;
	short territory_capture_time;
};

struct s_game_variant
{
	word flags;
	byte unused2;
	char description_index;
	wchar_t name[k_game_variant_name_length];
	long game_engine_index;
	c_flags_no_init<e_game_engine_flags, unsigned long, k_game_engine_flag_count> game_engine_flags;

	long round_setting;
	long score_to_win_round;
	long round_time_limit;
	long join_in_progress;
	long unused5C[6];

	long maximum_players;
	long maximum_living_players;
	long lives_per_round;
	long respawn_time;
	long suicide_penalty;
	long shield_setting;
	long unused8C[6];

	long team_score_setting;
	long team_respawn_setting;
	long betrayal_penalty;
	long unusedB0;
	long maximum_allowable_teams;
	long unusedB8[5];

	char vehicle_respawn_setting;
	char primary_light_land_vehicle;
	char secondary_light_land_vehicle;
	char primary_heavy_land_vehicle;
	char primary_flying_vehicle;
	char secondary_heavy_land_vehicle;
	char primary_turret_vehicle;
	char secondary_turret_vehicle;

	char weapon_set;
	char weapon_respawn_setting;
	char starting_equipment_primary;
	char starting_equipment_secondary;
	long unusedD8[6];

	union
	{
		s_slayer_variant slayer;
		s_ctf_variant ctf;
		s_oddball_variant oddball;
		s_king_variant king;
		s_juggernaut_variant juggernaut;
		s_territories_variant territories;
		long unused[16];
	} game_engine_variant;
};

/* ---------- prototypes */

void game_variants_initialize(void);
void game_variants_dispose(void);
void game_variants_enumerate_available_to_controller(e_controller_index controller_index, e_saved_game_file_type saved_game_file_type, word *count, long *const saved_game_file_indices);
long game_variant_new(e_controller_index controller_index, e_saved_game_file_type saved_game_file_type, wchar_t *name);
bool game_variant_get_blocking(long saved_game_file_index, s_game_variant *variant);
bool game_variant_get(long saved_game_file_index, s_game_variant *variant, s_saved_game_io_completion *in_out_completion);
bool game_variant_get_by_name(wchar_t const *saved_game_file_name, s_game_variant *variant, long *out_saved_game_file_index);
bool game_variant_is_default(long saved_game_file_index);
bool game_variant_save_blocking(long saved_game_file_index, s_game_variant *variant);
bool game_variant_save_nonblocking(long saved_game_file_index, s_game_variant *variant, s_saved_game_io_completion *in_out_completion);
word game_variants_number_of_default_variants_on_disk(void);
void build_built_in_game_variant_OLD_AND_BUSTED(e_built_in_game_variant built_in_game_variant, s_game_variant *variant);

#endif // __GAME_VARIANT_H__
