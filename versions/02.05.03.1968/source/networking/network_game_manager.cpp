/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "game/game.h"
#include "game/game_options.h"
#include "game/game_time.h"
#include "game/players.h"
#include "main/main_game.h"
#include "networking/network_game_globals.h"
#include "networking/network_game_manager.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\networking\\network_game_manager.cpp"

/* ---------- prototypes */

static int __cdecl sort_network_players(void const *p1, void const *p2);

/* ---------- public code */

void network_game_invalidate(network_game_data *game)
{
	long machine_index;

	match_assert(THIS_FILE, 35, game);

	csmemset(game, 0, sizeof(*game));
	csstrnzcpy(game->map_name, "", sizeof(game->map_name));
	game->machine_count = 0;
	game->player_count = 0;
	for (machine_index = 0; machine_index < MAXIMUM_NETWORK_MACHINE_COUNT; machine_index++)
	{
		network_game_invalidate_machine(game, machine_index);
	}
	csmemset(game->players, NONE, sizeof(game->players));
	game->minimum_players = MINIMUM_NETWORK_GAME_PLAYER_COUNT;
	game->maximum_players = NETWORK_GAME_MAXIMUM_PLAYER_COUNT;
}

void network_game_invalidate_machine(network_game_data *game, unsigned short machine_index)
{
	long player_index;

	match_assert(THIS_FILE, 61, game && (machine_index<MAXIMUM_NETWORK_MACHINE_COUNT));

	game->machines[machine_index].machine_index = NONE;
	game->machines[machine_index].name[0] = 0;
	for (player_index = 0; player_index < NETWORK_GAME_MAXIMUM_PLAYER_COUNT; player_index++)
	{
		if (game->players[player_index].machine_index == machine_index)
		{
			network_game_invalidate_player(&game->players[player_index]);
		}
	}
}

void network_game_invalidate_player(network_player *player)
{
	match_assert(THIS_FILE, 85, player);

	player->machine_index = NONE;
	player->machine_controller_index = INVALID_NETWORK_PLAYER_CONTROLLER_INDEX;
	player->team_index = NONE;
	player->player_list_index = NONE;
	player->name[0] = 0;
}

bool network_game_add_machine(network_game_data *game, network_machine *machine)
{
	bool success = false;
	long index;

	match_assert(THIS_FILE, 103, game && machine && network_machine_is_valid(machine));

	for (index = 0; index < MAXIMUM_NETWORK_MACHINE_COUNT; index++)
	{
		if (!network_machine_is_valid(&game->machines[index]))
		{
			csmemcpy(&game->machines[index], machine, sizeof(*machine));
			game->machine_count += 1;
			success = true;
			break;
		}
	}

	return success;
}

bool network_game_update_machine(network_game_data *game, network_machine *machine)
{
	bool success = false;
	long index;

	match_assert(THIS_FILE, 126, game && machine && network_machine_is_valid(machine));

	for (index = 0; index < MAXIMUM_NETWORK_MACHINE_COUNT; index++)
	{
		if (game->machines[index].machine_index == machine->machine_index)
		{
			csmemcpy(&game->machines[index], machine, sizeof(*machine));
			success = true;
			break;
		}
	}

	return success;
}

bool network_game_remove_machine(network_game_data *game, network_machine *machine)
{
	bool success = false;
	long index;

	match_assert(THIS_FILE, 148, game && machine);

	if (network_machine_is_valid(machine))
	{
		for (index = 0; index < MAXIMUM_NETWORK_MACHINE_COUNT; index++)
		{
			if (game->machines[index].machine_index == machine->machine_index)
			{
				long player_index;

				for (player_index = 0; player_index < NETWORK_GAME_MAXIMUM_PLAYER_COUNT; player_index++)
				{
					if (network_player_is_valid(&game->players[player_index]) &&
						game->players[player_index].machine_index == machine->machine_index)
					{
						if (!network_game_remove_player(game, &game->players[player_index]))
						{
							error(_error_silent, "failed to remove a machine's player");
						}
					}
				}

				network_game_invalidate_machine(game, machine->machine_index);
				game->machine_count -= 1;
				success = true;
				break;
			}
		}
	}

	return success;
}

long network_game_find_player(network_game_data *game, network_player *player)
{
	long result = NONE;
	long player_index;

	for (player_index = 0; player_index < NETWORK_GAME_MAXIMUM_PLAYER_COUNT; player_index++)
	{
		if (game->players[player_index].machine_index == player->machine_index &&
			game->players[player_index].machine_controller_index == player->machine_controller_index)
		{
			result = player_index;
			break;
		}
	}

	return result;
}

bool network_game_add_player(network_game_data *game, network_player *player)
{
	bool success = false;
	long player_index;

	match_assert(THIS_FILE, 206, game && player);

	if (game->player_count < game->maximum_players)
	{
		if (network_player_is_valid(player))
		{
			bool already_in_game = false;

			for (player_index = 0; player_index < NETWORK_GAME_MAXIMUM_PLAYER_COUNT; player_index++)
			{
				if (game->players[player_index].machine_index == player->machine_index &&
					game->players[player_index].machine_controller_index == player->machine_controller_index)
				{
					already_in_game = true;
					break;
				}
			}

			if (!already_in_game)
			{
				long new_player_index = NONE;

				if (player->player_list_index != NONE)
				{
					if (game->players[player->player_list_index].player_list_index == NONE)
					{
						new_player_index = player->player_list_index;
					}
					else
					{
						error(_error_silent, "specified player index #%d is already taken", player->player_list_index);
					}
				}
				else
				{
					for (player_index = 0; player_index < NETWORK_GAME_MAXIMUM_PLAYER_COUNT; player_index++)
					{
						if (game->players[player_index].player_list_index == NONE)
						{
							new_player_index = player_index;
							break;
						}
					}
				}

				if (new_player_index != NONE)
				{
					player->player_list_index = (char)new_player_index;
					csmemcpy(&game->players[new_player_index], player, sizeof(*player));
					game->player_count += 1;
					success = true;
				}
				else
				{
					error(_error_silent, "player addition failed - no slots free");
				}
			}
			else
			{
				error(_error_silent, "player addition failed - already in game");
			}
		}
		else
		{
			error(_error_silent, "player addition failed - invalid player");
		}
	}
	else
	{
		error(_error_silent, "game is already at maximum players; can't add new player");
	}

	return success;
}

bool network_game_update_player(network_game_data *game, network_player *player)
{
	bool success = false;

	match_assert(THIS_FILE, 293, game && player);

	if (network_game_player_is_valid(player, game))
	{
		network_player *game_player = &game->players[player->player_list_index];

		if (game_player->machine_controller_index == player->machine_controller_index &&
			game_player->machine_index == player->machine_index)
		{
			csmemcpy(game_player, player, sizeof(*player));
			success = true;
		}
		else
		{
			error(_error_silent, "tried to update a player with indvalid data");
		}
	}
	else
	{
		error(_error_silent, "tried to update a player with indvalid data");
	}

	return success;
}

bool network_game_remove_player(network_game_data *game, network_player *player)
{
	bool success = false;

	match_assert(THIS_FILE, 324, game && player);

	if (network_game_player_is_valid(player, game))
	{
		long player_index;

		for (player_index = 0; player_index < NETWORK_GAME_MAXIMUM_PLAYER_COUNT; player_index++)
		{
			if (network_player_is_valid(&game->players[player_index]) &&
				game->players[player_index].machine_index == player->machine_index &&
				game->players[player_index].machine_controller_index == player->machine_controller_index)
			{
				network_game_invalidate_player(&game->players[player_index]);
				game->player_count -= 1;
				success = true;
				break;
			}
		}
	}
	else
	{
		error(_error_silent, "tried to remove a player with indvalid data");
	}

	return success;
}

bool network_game_create_game_objects(network_game_data *game, unsigned short player_mask)
{
	game_options options;
	short game_connection;

	match_assert(THIS_FILE, 406, game);

	game_connection = global_network_game_server_get() ? _game_connection_network_server : _game_connection_network_client;

	game_options_new(&options);
	csstrnzcpy(options.map_name, game->map_name, sizeof(options.map_name));
	options.game_mode = _game_mode_multiplayer;
	options.random_seed = network_game_get_random_seed();
	options.game_variant = game->variant;

	qsort(game->players, NUMBEROF(game->players), sizeof(game->players[0]), sort_network_players);

	return main_game_change_immediate(game_connection, &options, player_mask, game->players);
}

void network_game_spawn_player(network_player *player)
{
	s_player_configuration new_player;
	long player_index;

	match_assert(THIS_FILE, 432, network_player_is_valid(player));

	csmemset(&new_player, 0, sizeof(new_player));
	csmemcpy(new_player.name, player->name, sizeof(new_player.name));
	new_player.primary_color_index = player->primary_color_index;
	new_player.team_index = player->team_index;

	player_index = player_new(player->machine_index, player->machine_controller_index, player->machine_controller_index, network_game_player_is_local(player), &new_player);
	match_assert(THIS_FILE, 442, player_index!=NONE);

	player->player_list_index = (char)(player_index & 0xFF);
}

bool network_game_player_is_valid(network_player *player, network_game_data *game)
{
	bool success = false;

	match_assert(THIS_FILE, 456, player && game);

	if (network_player_is_valid(player))
	{
		long player_index;

		for (player_index = 0; player_index < NETWORK_GAME_MAXIMUM_PLAYER_COUNT; player_index++)
		{
			if (game->players[player_index].machine_index == player->machine_index &&
				game->players[player_index].machine_controller_index == player->machine_controller_index)
			{
				success = true;
				break;
			}
		}
	}

	return success;
}

bool network_player_is_valid(network_player *player)
{
	bool valid = player &&
		player->machine_controller_index >= 0 && player->machine_controller_index < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS &&
		player->machine_index >= 0 && player->machine_index < MAXIMUM_NETWORK_MACHINE_COUNT;

	return valid;
}

/* ---------- private code */

static int __cdecl sort_network_players(void const *p1, void const *p2)
{
	int result = 0;
	network_player *player1;
	network_player *player2;

	match_assert(THIS_FILE, 358, p1 && p2);

	player1 = (network_player *)p1;
	player2 = (network_player *)p2;

	if (!network_player_is_valid(player1) && !network_player_is_valid(player2))
	{
		result = 0;
	}
	else if (!network_player_is_valid(player1) && network_player_is_valid(player2))
	{
		result = 1;
	}
	else if (network_player_is_valid(player1) && !network_player_is_valid(player2))
	{
		result = -1;
	}
	else if (player1->machine_index > player2->machine_index)
	{
		result = 1;
	}
	else if (player1->machine_index < player2->machine_index)
	{
		result = -1;
	}
	else if (player1->machine_controller_index > player2->machine_controller_index)
	{
		result = 1;
	}
	else if (player1->machine_controller_index < player2->machine_controller_index)
	{
		result = -1;
	}
	else
	{
		match_vassert(THIS_FILE, 393, false, "multiple players on the same machine cannot have the same controller index");
	}

	return result;
}
