#ifndef __GAME_VARIANT_H__
#define __GAME_VARIANT_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	_game_engine_none = 0,
	_game_engine_ctf,
	_game_engine_slayer,
	_game_engine_oddball,
	_game_engine_king,
	_game_engine_race,
	_game_engine_terminator,
	_game_engine_stub,
	NUMBER_OF_GAME_ENGINES,
	FIRST_USABLE_GAME_ENGINE_INDEX = _game_engine_ctf,
	LAST_USABLE_GAME_ENGINE_INDEX = _game_engine_race
};

/* what the scenario matches the game engine with, besides the indices of the game engines */
enum
{
	_game_engine_ignored1 = NUMBER_OF_GAME_ENGINES,
	_game_engine_ignored2,
	_game_engine_ignored3,
	_game_engine_ignored4,
	_game_engine_all,
	_game_engine_all_non_team,
	_game_engine_all_normal,
	NUMBER_OF_GAME_MATCHING_OPTIONS
};

/* game_variant.flags */
enum
{
	_variant_is_system_default_bit = 0,
	NUMBER_OF_GAME_VARIANT_FLAGS
};

/* universal_variant.flags */
enum game_engine_universal_variant_flags
{
	_allow_motion_tracker_bit = 0,
	_allow_friendly_navpoints_bit,
	_infinite_grenades_bit,
	_no_shields_bit,
	_always_invisible_bit,
	_generic_starting_equipment_bit,
	_motion_tracker_no_enemies,
	NUMBER_OF_GAME_ENGINE_UNIVERSAL_VARIANT_FLAGS
};

/* universal_variant.goal_radar */
enum goal_radar
{
	_radar_motion_tracker = 0,
	_radar_nav_point,
	_radar_none
};

/* universal_variant.weapon_set */
enum game_engine_weapons
{
	_game_engine_weapons_normal = 0,
	_game_engine_weapons_pistols,
	_game_engine_weapons_assault_rifles,
	_game_engine_weapons_plasma_weapons,
	_game_engine_weapons_sniping,
	_game_engine_weapons_no_sniping,
	_game_engine_weapons_rocket_launchers,
	_game_engine_weapons_shotguns,
	_game_engine_weapons_short_range,
	_game_engine_weapons_human,
	_game_engine_weapons_no_grenades,
	NUMBER_OF_GAME_ENGINE_WEAPON_SETS
};

/* universal_variant.vehicle_set */
enum game_engine_vehicles
{
	_game_engine_vehicles_default = 0,
	_game_engine_vehicles_none,
	_game_engine_vehicles_warthog,
	_game_engine_vehicles_ghost,
	_game_engine_vehicles_tank,
	NUMBER_OF_GAME_ENGINE_VEHICLE_SETS
};

/* oddball_variant.speed_with_ball */
enum oddball_speed
{
	_oddball_speed_slow = 0,
	_oddball_speed_normal,
	_oddball_speed_faster,
	NUMBER_OF_ODDBALL_SPEEDS
};

/* oddball_variant.oddball_ball_type */
enum oddball_ball_type
{
	_oddball_normal = 0,
	_oddball_magic,
	_oddball_terminator
};

/* race_variant.race_type */
enum race_type
{
	_race_type_normal = 0,
	_race_type_any_order,
	_race_type_flag_rally
};

/* race_variant.team_scoring */
enum race_team_scoring
{
	_race_team_scoring_min = 0,
	_race_team_scoring_max,
	_race_team_scoring_accumulate
};

enum
{
	MAXIMUM_GAME_VARIANT_NAME_LENGTH = 12
};

/* ---------- types */

struct universal_variant
{
	bool teams;
	long flags;
	long goal_radar;
	bool odd_man_out;
	long respawn_time_growth;
	long respawn_time;
	long suicide_penalty;
	long lives;
	real health;
	long score_to_win;
	long weapon_set;
	long vehicle_set;
};

struct ctf_variant
{
	bool assault;
	bool reset_on_capture;
	bool flag_must_reset;
	bool flag_at_home_to_score;
	long single_flag_time;
};

struct slayer_variant
{
	bool no_death_bonus;
	bool no_kill_penalty;
	bool kill_in_order;
};

struct king_variant
{
	bool moving_hill;
};

struct oddball_variant
{
	bool random_start;
	bool ball_spawn_delay;
	long speed_with_ball;
	long trait_with_ball;                            /* game_engine_trait */
	long trait_without_ball;                         /* game_engine_trait */
	long oddball_ball_type;
	long ball_spawn_count;
};

struct race_variant
{
	long race_type;
	long team_scoring;
};

struct terminator_variant
{
	long ignored;
};

union game_engine_variant
{
	ctf_variant ctf;
	slayer_variant slayer;
	king_variant king;
	oddball_variant oddball;
	race_variant race;
	terminator_variant terminator;
};

struct game_variant
{
	wchar_t human_readable_game_description[MAXIMUM_GAME_VARIANT_NAME_LENGTH];
	long game_engine_index;
	universal_variant universal_variant;
	game_engine_variant game_engine_variant;
	word flags;
};

/* ---------- prototypes */

void game_variants_initialize(void);
void game_variants_dispose(void);
void game_variants_enumerate_available_to_controller(char controller_index, word *variant_count, long *const variant_indices);
long game_variant_new(char controller_index, wchar_t *name);
void game_variant_delete(long variant_index);
bool game_variant_get(long variant_index, game_variant *variant);
bool game_variant_get_by_name(char const *name, game_variant *variant);
void game_variant_save(long variant_index, game_variant *variant);
word game_variants_number_of_default_variants_on_disk(void);

#endif // __GAME_VARIANT_H__
