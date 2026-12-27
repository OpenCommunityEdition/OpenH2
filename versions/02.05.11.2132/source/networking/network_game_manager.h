#ifndef __NETWORK_GAME_MANAGER_H__
#define __NETWORK_GAME_MANAGER_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "saved_games/game_variant.h"

/* ---------- constants */

enum
{
	MAXIMUM_NETWORK_MACHINE_COUNT = 4,
	MINIMUM_NETWORK_GAME_PLAYER_COUNT = 2,
	NETWORK_GAME_MAXIMUM_PLAYER_COUNT = 16,
	MAXIMUM_NETWORK_GAME_PLAYER_NAME_LENGTH = 12,
	MAXIMUM_NETWORK_GAME_MACHINE_NAME_LENGTH = 16,
	MAXIMUM_NETWORK_GAME_NAME_LENGTH = 16,
	MAXIMUM_NETWORK_GAME_SERVER_PASSWORD_LENGTH = 8,
	MAXIMUM_NETWORK_MAP_NAME_LENGTH = 128,
	NETWORK_SERVER_PORT = 5150,
	NETWORK_CLIENT_PORT = 5151,
	INVALID_NETWORK_PLAYER_CONTROLLER_INDEX = 127
};

/* ---------- macros */

#define network_machine_is_valid(machine) ((machine) && (machine)->machine_index>=0 && (machine)->machine_index<MAXIMUM_NETWORK_MACHINE_COUNT)

/* ---------- types */

struct network_player
{
	wchar_t name[MAXIMUM_NETWORK_GAME_PLAYER_NAME_LENGTH];
	char primary_color_index;
	char machine_index;
	char machine_controller_index;
	char team_index;
	char player_list_index;
	char pad[3];
};

struct network_machine
{
	wchar_t name[MAXIMUM_NETWORK_GAME_MACHINE_NAME_LENGTH];
	char machine_index;
	char pad[3];
};

struct network_game_data
{
	wchar_t name[MAXIMUM_NETWORK_GAME_NAME_LENGTH];
	char map_name[MAXIMUM_NETWORK_MAP_NAME_LENGTH];
	game_variant variant;
	char unused;
	char minimum_players;
	char maximum_players;
	char maximum_teams;
	short difficulty_level;
	short machine_count;
	network_machine machines[MAXIMUM_NETWORK_MACHINE_COUNT];
	short player_count;
	network_player players[NETWORK_GAME_MAXIMUM_PLAYER_COUNT];
	word pad;
	unsigned long network_game_random_seed;
	long number_of_games_played;
};

/* ---------- prototypes */

void network_game_invalidate(network_game_data *game);
void network_game_invalidate_machine(network_game_data *game, unsigned short machine_index);
void network_game_invalidate_player(network_player *player);
bool network_game_add_machine(network_game_data *game, network_machine *machine);
bool network_game_update_machine(network_game_data *game, network_machine *machine);
bool network_game_remove_machine(network_game_data *game, network_machine *machine);
long network_game_find_player(network_game_data *game, network_player *player);
bool network_game_add_player(network_game_data *game, network_player *player);
bool network_game_update_player(network_game_data *game, network_player *player);
bool network_game_remove_player(network_game_data *game, network_player *player);
bool network_game_create_game_objects(network_game_data *game, unsigned short player_mask);
void network_game_spawn_player(network_player *player);
bool network_game_player_is_valid(network_player *player, network_game_data *game);
bool network_player_is_valid(network_player *player);

#endif // __NETWORK_GAME_MANAGER_H__
