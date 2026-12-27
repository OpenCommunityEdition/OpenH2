#ifndef __MULTIPLAYER_DEFINITIONS_H__
#define __MULTIPLAYER_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define MULTIPLAYER_GLOBALS_DEFINITION_TAG 'mulg'

enum e_dynamic_respawn_zone_type
{
	_dynamic_spawn_zone_enemy = 0,
	_dynamic_spawn_zone_friend,
	_dynamic_spawn_zone_enemy_vehicle,
	_dynamic_spawn_zone_friend_vehicle,
	_dynamic_spawn_zone_empty_vehicle,
	_dynamic_spawn_zone_oddball_inclusion,
	_dynamic_spawn_zone_oddball_exclusion,
	_dynamic_spawn_zone_hill_inclusion,
	_dynamic_spawn_zone_hill_exclusion,
	_dynamic_spawn_zone_last_race_flag,
	_dynamic_spawn_zone_dead_ally,
	_dynamic_spawn_zone_controlled_territory,
	k_number_of_dynamic_spawn_zones
};

/* s_game_engine_status_response.state, c_game_engine::get_player_state_index */
enum e_game_engine_status
{
	_game_engine_status_waiting_for_space_to_clear = 0,
	_game_engine_status_observing,
	_game_engine_status_respawning_soon,
	_game_engine_status_sitting_out,
	_game_engine_status_out_of_lives,
	_game_engine_status_playing_winning,
	_game_engine_status_playing_tied,
	_game_engine_status_playing_losing,
	_game_engine_status_game_over_won,
	_game_engine_status_game_over_tied,
	_game_engine_status_game_over_lost,
	_game_engine_status_you_have_flag,
	_game_engine_status_enemy_has_your_flag,
	_game_engine_status_flag_away_from_home,
	_game_engine_status_carrying_oddball,
	_game_engine_status_you_are_juggernaut,
	_game_engine_status_you_control_hill,
	_game_engine_status_switching_sides_soon,
	_game_engine_status_recently_started,
	_game_engine_status_you_have_bomb,
	_game_engine_status_flag_contested,
	_game_engine_status_bomb_contested,
	_game_engine_limited_lives_left_multiple,
	_game_engine_limited_lives_left_single,
	_game_engine_limited_lives_left_final,
	_game_engine_status_playing_winning_unlimited,
	_game_engine_status_playing_tied_unlimited,
	_game_engine_status_playing_losing_unlimited,
	k_game_engine_status_count
};

/* s_multiplayer_runtime_globals_definition.vehicles */
enum e_multiplayer_vehicle_list
{
	_vehicle_list_warthog = 0,
	_vehicle_list_ghost,
	_vehicle_list_scorpion,
	_vehicle_list_wraith,
	_vehicle_list_banshee,
	_vehicle_list_spectre,
	_vehicle_list_unused6,
	_vehicle_list_machine_gun_turret,
	_vehicle_list_unused8,
	_vehicle_list_unused9,
	_vehicle_list_needler_turret
};

/* s_multiplayer_runtime_globals_definition.powerups */
enum
{
	_powerup_list_active_camouflage = 0,
	_powerup_list_overshield
};

/* s_multiplayer_runtime_globals_definition.weapons */
enum e_weapon_type
{
	_weapon_list_magnum = 0,
	_weapon_list_smg,
	_weapon_list_shotgun,
	_weapon_list_battle_rifle,
	_weapon_list_sniper_rifle,
	_weapon_list_rocket_launcher,
	_weapon_list_plasma_pistol,
	_weapon_list_plasma_rifle,
	_weapon_list_brute_plasma_rifle,
	_weapon_list_needler,
	_weapon_list_carbine,
	_weapon_list_disintegrator,
	_weapon_list_brute_shot,
	_weapon_list_beam_rifle,
	_weapon_list_energy_sword,
	_weapon_list_fuel_rod_gun,
	_weapon_list_sentinel_beam,
	_weapon_list_sentinel_rpg
};

/* ---------- types */

struct s_multiplayer_universal_globals_definition
{
	tag_reference random_names;
	tag_reference team_names;
	tag_block team_colors;                        /* real_rgb_color */
	tag_reference multiplayer_text;
};

struct s_dynamic_spawn_zone_definition
{
	real inner_radius;
	real outer_radius;
	real weight;
	byte unknownC[0x10];
};

struct s_multiplayer_constants
{
	real spawn_random_max;
	real teleporter_recharge_time;
	real grenade_danger_weight;
	real grenade_danger_inner_radius;
	real grenade_danger_outer_radius;
	real grenade_danger_lead_time;
	real moving_vehicle_danger_minimum_speed;
	real moving_vehicle_danger_weight;
	real moving_vehicle_danger_radius;
	real moving_vehicle_danger_lead_time;
	real vehicle_nearby_player_distance;
	byte unknown2C[0x94];
	tag_reference hill_shader;
	byte unknownC8[0x10];
	real flag_reset_stop_distance;
	tag_reference bomb_explode_effect;
	tag_reference bomb_explode_damage_effect;
	tag_reference bomb_defuse_effect;
	string_id bomb_defusal_string;
	string_id blocked_teleporter_string;
	byte unknownFC[0x64];
};

struct s_game_engine_status_response
{
	word flags;
	word unused1;
	short state;
	word unused2;
	string_id ffa_message;
	string_id team_message;
	tag_reference sound;
	long sound_repeat_time;
};

struct s_multiplayer_runtime_globals_definition
{
	tag_reference flag;
	tag_reference ball;
	tag_reference default_biped;
	tag_reference flag_shader;
	tag_reference hill_shader;
	tag_reference head;
	tag_reference juggernaut_powerup;
	tag_reference bomb;
	tag_reference unused_references[5];
	tag_block weapons;                            /* tag_reference */
	tag_block vehicles;                           /* tag_reference */
	tag_block grenades;                           /* tag_reference */
	tag_block powerups;                           /* tag_reference */
	tag_reference multiplayer_text;
	tag_block multiplayer_sounds;                 /* tag_reference */
	tag_block general_events;                     /* s_multiplayer_event_response_definition */
	tag_block flavor_events;                      /* s_multiplayer_event_response_definition */
	tag_block slayer_events;                      /* s_multiplayer_event_response_definition */
	tag_block ctf_events;                         /* s_multiplayer_event_response_definition */
	tag_block oddball_events;                     /* s_multiplayer_event_response_definition */
	tag_block race_events;                        /* s_multiplayer_event_response_definition */
	tag_block king_events;                        /* s_multiplayer_event_response_definition */
	tag_block headhunter_events;                  /* s_multiplayer_event_response_definition */
	tag_block juggernaut_events;                  /* s_multiplayer_event_response_definition */
	tag_block territories_events;                 /* s_multiplayer_event_response_definition */
	tag_block assault_events;                     /* s_multiplayer_event_response_definition */
	tag_block unused_events[4];
	tag_reference default_item_collections[2];
	long default_frag_grenade_count;
	long default_plasma_grenade_count;
	long unused1[10];
	real dynamic_spawn_upper_height;
	real dynamic_spawn_lower_height;
	long unused2[10];
	s_dynamic_spawn_zone_definition dynamic_spawn_zones[k_number_of_dynamic_spawn_zones];
	long unused3[152];
	tag_block multiplayer_constants;              /* s_multiplayer_constants */
	tag_block status_responses;                   /* s_game_engine_status_response */
	tag_reference hud_definition;
	tag_reference scoreboard_emblem_shader;
	tag_reference scoreboard_emblem_bitmap;
	tag_reference scoreboard_dead_emblem_shader;
	tag_reference scoreboard_dead_emblem_bitmap;
};

struct s_multiplayer_globals_definition
{
	tag_block universal;                          /* s_multiplayer_universal_globals_definition */
	tag_block runtime;                            /* s_multiplayer_runtime_globals_definition */
};

#endif // __MULTIPLAYER_DEFINITIONS_H__
