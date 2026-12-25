#ifndef __SCENARIO_DEFINITIONS_H__
#define __SCENARIO_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

/* s_static_spawn_zone_data.relevant_games */
enum
{
	_static_spawn_zone_slayer_bit = 0,
	_static_spawn_zone_oddball_bit,
	_static_spawn_zone_king_bit,
	_static_spawn_zone_ctf_bit,
	_static_spawn_zone_race_bit,
	_static_spawn_zone_headhunter_bit,
	_static_spawn_zone_juggernaut_bit,
	_static_spawn_zone_territories_bit
};

/* s_static_spawn_zone_data.flags */
enum
{
	_static_spawn_zone_disabled_if_flag_home_bit = 0,
	_static_spawn_zone_disabled_if_flag_away_bit,
	_static_spawn_zone_disabled_if_bomb_home_bit,
	_static_spawn_zone_disabled_if_bomb_away_bit
};

/* ---------- types */

struct s_dynamic_spawn_zone_overload
{
	short dynamic_zone_type;
	short pad;
	real inner_radius;
	real outer_radius;
	real weight;
};

struct s_static_spawn_zone_data
{
	string_id name;
	unsigned long relevant_team_designators;
	unsigned long relevant_games;
	unsigned long flags;
};

struct s_static_spawn_zone
{
	s_static_spawn_zone_data data;
	real_point3d position;
	real lower_height;
	real upper_height;
	real inner_radius;
	real outer_radius;
	real weight;
};

struct s_scenario_spawn_data
{
	real dynamic_spawn_lower_height;
	real dynamic_spawn_upper_height;
	real game_object_reset_height;
	long unused[15];
	tag_block dynamic_spawn_overloads;            /* s_dynamic_spawn_zone_overload */
	tag_block scenario_respawn_zones;             /* s_static_spawn_zone */
	tag_block scenario_initial_spawn_zones;       /* s_static_spawn_zone */
};

#endif // __SCENARIO_DEFINITIONS_H__
