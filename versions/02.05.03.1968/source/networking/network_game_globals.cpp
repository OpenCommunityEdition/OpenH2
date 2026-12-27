/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "game/game.h"
#include "game/game_time.h"
#include "game/player_queues_new.h"
#include "game/players.h"
#include "main/main.h"
#include "main/main_game.h"
#include "math/random_math.h"
#include "networking/network_client_manager.h"
#include "networking/network_game_globals.h"
#include "networking/network_game_manager.h"
#include "networking/network_messages.h"
#include "networking/network_server_manager.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\networking\\network_game_globals.cpp"

enum
{
	MINIMUM_CLIENT_UPDATE_INTERVAL_MILLISECONDS = 16
};

/* ---------- globals */

static network_game_server *global_network_game_server;
static network_game_client *global_network_game_client;
static bool accept_remote_connections;
static bool quickstart_network_game_active;
static bool want_to_teardown_networking;
static unsigned long last_client_update_time;

/* ---------- public code */

bool network_game_is_active(void)
{
	return global_network_game_client || global_network_game_server;
}

void network_game_set_number_of_games_played(long number_of_games_played)
{
	network_game_data *game;

	if (global_network_game_server)
	{
		game = network_game_server_get_game(global_network_game_server);
		game->number_of_games_played = number_of_games_played;
	}

	if (global_network_game_client)
	{
		game = network_game_client_get_game(global_network_game_client);
		game->number_of_games_played = number_of_games_played;
	}
}

void network_game_set_map_name_direct(char const *map_name)
{
	network_game_server *server = global_network_game_server_get();

	if (server)
	{
		network_game_server_change_map_name(server, map_name);
	}
}

long network_game_get_number_of_games_played(void)
{
	network_game_data *game = network_game_get_game();

	match_assert(THIS_FILE, 94, game);

	return game->number_of_games_played;
}

void network_game_set_random_seed(unsigned long seed)
{
	network_game_data *game;

	if (global_network_game_server)
	{
		game = network_game_server_get_game(global_network_game_server);
		game->network_game_random_seed = seed;
	}

	if (global_network_game_client)
	{
		game = network_game_client_get_game(global_network_game_client);
		game->network_game_random_seed = seed;
	}
}

unsigned long network_game_get_random_seed(void)
{
	network_game_data *game = network_game_get_game();

	match_assert(THIS_FILE, 124, game);

	return game->network_game_random_seed;
}

network_game_data *network_game_get_game(void)
{
	network_game_data *game;

	if (global_network_game_server)
	{
		game = network_game_server_get_game(global_network_game_server);
	}
	else if (global_network_game_client)
	{
		game = network_game_client_get_game(global_network_game_client);
	}
	else
	{
		game = NULL;
	}

	return game;
}

bool network_game_player_is_local(network_player *player)
{
	bool is_local;

	if (player && network_player_is_valid(player) && global_network_game_client)
	{
		network_machine *machine = network_game_client_get_machine(global_network_game_client);

		is_local = machine && machine->machine_index == player->machine_index;
	}
	else if (game_connection_get() == _game_connection_film_playback)
	{
		match_assert(THIS_FILE, 164, player);

		is_local = player->machine_index == 0;
	}
	else
	{
		is_local = true;
	}

	return is_local;
}

void network_game_accept_remote_connections(bool accept)
{
	accept_remote_connections = accept;
}

bool network_game_should_accept_remote_connections(void)
{
	return accept_remote_connections;
}

bool network_game_is_splitscreen_local(void)
{
	return global_network_game_server && !accept_remote_connections;
}

void network_game_set_quickstart_local(void)
{
	quickstart_network_game_active = true;
}

bool network_game_is_quickstart_local(void)
{
	return network_game_is_splitscreen_local() && quickstart_network_game_active == true;
}

void network_game_abort_with_error(void)
{
	main_menu_launch();
	network_game_abort();
}

void network_game_update(void)
{
	bool success = true;

	if (network_game_is_active())
	{
		match_assert(THIS_FILE, 237, game_is_networked() || game_is_ui_shell() || (main_game_change_in_progress() && !game_in_progress()));
		match_assert(THIS_FILE, 239, global_network_game_client);

		success = network_game_client_start_frame();
		if (global_network_game_server)
		{
			success = success && network_game_server_start_frame();
		}
	}

	if (!success)
	{
		network_game_abort_with_error();
	}
}

void network_game_process_input(void)
{
	bool success = true;

	switch (game_connection_get())
	{
	case _game_connection_network_client:
	case _game_connection_network_server:
		success = network_game_client_end_frame();
		break;
	}

	if (!success)
	{
		network_game_abort_with_error();
	}
}

network_game_server *global_network_game_server_get(void)
{
	return global_network_game_server;
}

bool create_global_network_game_server(void)
{
	match_assert(THIS_FILE, 290, global_network_game_server==NULL);

	global_network_game_server = network_game_server_create();
	if (global_network_game_server)
	{
		network_game_set_random_seed(_random(get_global_local_random_seed_address(), THIS_FILE, 295));
	}

	return global_network_game_server != NULL;
}

void dispose_global_network_game_server(void)
{
	if (global_network_game_server)
	{
		network_game_server_dispose(global_network_game_server);
		global_network_game_server = NULL;
		quickstart_network_game_active = false;
	}
}

bool network_game_server_start_frame(void)
{
	bool success = true;

	if (global_network_game_server)
	{
		success = network_game_server_idle(global_network_game_server);
	}
	else
	{
		error(_error_silent, "no network game server");
	}

	return success;
}

network_game_client *global_network_game_client_get(void)
{
	return global_network_game_client;
}

bool create_global_network_game_client(void)
{
	match_assert(THIS_FILE, 346, global_network_game_client==NULL);

	global_network_game_client = network_game_client_create();
	if (global_network_game_client)
	{
		want_to_teardown_networking = false;
	}

	return global_network_game_client != NULL;
}

void dispose_global_network_game_client(void)
{
	if (global_network_game_client)
	{
		network_game_client_dispose(global_network_game_client);
		global_network_game_client = NULL;
	}
	want_to_teardown_networking = false;
}

bool network_game_client_start_frame(void)
{
	static word last_state = (word)NONE;
	bool success = true;

	if (want_to_teardown_networking)
	{
		dispose_global_network_game_client();
		dispose_global_network_game_server();
		main_menu_launch();
	}
	else
	{
		success = network_game_client_idle(global_network_game_client);
		if (success)
		{
			if (network_game_client_get_error(global_network_game_client) == 0)
			{
				word progress;
				word client_state = network_game_client_get_state(global_network_game_client, &progress);

				switch (client_state)
				{
				case _network_game_client_state_searching:
					if (last_state != client_state)
					{
						network_event("searching for a network game ...");
					}
					break;
				case _network_game_client_state_joining:
					if (last_state != client_state)
					{
						network_event("joining a network game ...");
					}
					break;
				case _network_game_client_state_pregame:
					if (last_state != client_state)
					{
						network_event("waiting for game to start ...");
					}
					break;
				case _network_game_client_state_ingame:
					if (last_state != client_state)
					{
						network_event("client signalled to begin loading for network game");
					}
					break;
				case _network_game_client_state_postgame:
					if (last_state != client_state)
					{
						network_event("waiting for game to restart ...");
					}
					break;
				default:
					match_vassert(THIS_FILE, 417, false, "client is in an unknown state");
					break;
				}

				last_state = client_state;
			}
			else
			{
				network_event("internal networking error [network_game_client_get_error()!=0]");
				success = false;
			}
		}
		else
		{
			network_event("internal networking error [network_game_client_idle() failed]");
		}
	}

	return success;
}

bool network_game_client_end_frame(void)
{
	bool success = true;

	if (!global_network_game_client)
	{
		game_time_reset();
	}
	else if (network_game_client_get_state(global_network_game_client, NULL) == _network_game_client_state_ingame)
	{
		unsigned long time = system_milliseconds();

		if (time - last_client_update_time >= MINIMUM_CLIENT_UPDATE_INTERVAL_MILLISECONDS &&
			network_game_client_server_has_started_game(global_network_game_client))
		{
			player_action_collection action_collection;
			message_client_game_update update_message;

			update_message.bits = network_client_get_oos(global_network_game_client) ?
				(network_game_client_get_next_update_number(global_network_game_client) & CLIENT_UPDATE_NUMBER_MASK) | FLAG(_client_update_out_of_sync_bit) :
				network_game_client_get_next_update_number(global_network_game_client) & CLIENT_UPDATE_NUMBER_MASK;
			update_message.player_count = (short)players_user_active_count();
			update_client_build_client_update(&action_collection);
			csmemcpy(update_message.action_update, &action_collection, sizeof(action_collection));
			network_game_client_send_update_packet(global_network_game_client, &update_message);
			last_client_update_time = time;
		}
	}

	return success;
}

short network_game_client_get_local_machine_index(void)
{
	short machine_index = NONE;

	if (global_network_game_client)
	{
		network_machine *machine = network_game_client_get_machine(global_network_game_client);

		if (machine)
		{
			machine_index = machine->machine_index;
		}
	}

	return machine_index;
}

void network_game_client_player_quit(char controller_index)
{
	if (global_network_game_client)
	{
		network_machine *machine = network_game_client_get_machine(global_network_game_client);
		network_game_data *game = network_game_client_get_game(global_network_game_client);
		network_player *player = NULL;
		long index;

		if (machine)
		{
			for (index = 0; index < NETWORK_GAME_MAXIMUM_PLAYER_COUNT; index++)
			{
				if (network_player_is_valid(&game->players[index]) &&
					game->players[index].machine_index == machine->machine_index &&
					game->players[index].machine_controller_index == controller_index)
				{
					player = &game->players[index];
					break;
				}
			}
		}

		if (player)
		{
			if (!network_game_client_request_remove_player(global_network_game_client, player))
			{
				error(_error_silent, "failed to request player removal in-game for player #%d", player->machine_controller_index);
			}
		}
		else
		{
			error(_error_silent, "there is no player on controller #%d to remove", controller_index);
		}
	}
}

void network_game_abort(void)
{
	want_to_teardown_networking = true;
}

void network_game_client_request_immediate_start(void)
{
	if (global_network_game_client)
	{
		if (!network_game_client_request_start_time_change(global_network_game_client, _game_start_request_start_now))
		{
			error(_error_silent, "network_game_client_request_start() failed");
		}
	}
}

void network_game_client_map_loaded(void)
{
	if (global_network_game_client)
	{
		network_game_client_keep_alive(global_network_game_client);
	}
}
