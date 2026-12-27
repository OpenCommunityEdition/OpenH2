#ifndef __GAME_OPTIONS_H__
#define __GAME_OPTIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game.h"
#include "input/controllers.h"
#include "main/levels.h"
#include "saved_games/game_variant.h"

/* ---------- forward declarations */

enum e_main_menu_entry_point;

/* ---------- types */

struct game_options
{
	long game_mode;
	unsigned long random_seed;
	char map_name[256];

	short campaign_difficulty;
	char campaign_player_count;
	bool campaign_allow_persistent_storage;

	char multiplayer_player_count;
	game_variant game_variant;

	e_main_menu_entry_point main_menu_entry_point;
	bool load_level_only;
};

#endif // __GAME_OPTIONS_H__
