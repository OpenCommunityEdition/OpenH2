#ifndef __GAME_ENGINE_TERRITORIES_H__
#define __GAME_ENGINE_TERRITORIES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game_engine.h"
#include "memory/static_arrays.h"

/* ---------- constants */

enum
{
	k_maximum_territory_players = 16
};

/* ---------- forward declarations */

class c_game_engine;

/* ---------- types */

struct s_territories_player_data
{
	short contest_ticks;
	short capture_ticks;
	char last_territory_index;
	char territory_index;
	byte progress;
};

struct s_territories_globals
{
	c_static_array<real, k_maximum_territories_flags> territory_radii;
	c_static_array<real, k_maximum_territories_flags> territory_bottoms;
	c_static_array<real, k_maximum_territories_flags> territory_tops;
	c_static_array<short, k_maximum_territories_flags> netpoint_indices;
	c_static_array<long, k_maximum_territories_flags> controller_player_indices;
	c_static_array<s_territories_player_data, k_maximum_territory_players> players;
	short contest_ticks;
	short capture_ticks;
	short territory_count;
};

/* ---------- globals */

extern c_game_engine *territories_engine;

#endif // __GAME_ENGINE_TERRITORIES_H__
